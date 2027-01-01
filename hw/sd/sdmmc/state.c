/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "qemu/osdep.h"
#include "qemu/bitmap.h"
#include "qapi/error.h"
#include "qobject/qbool.h"
#include "qobject/qdict.h"
#include "qobject/qjson.h"
#include "qobject/qlist.h"
#include "qobject/qnum.h"
#include "state.h"

#define SDMMC_FILE_FORMATS 8

static QDict *sdmmc_state_encode_write_protect(const SdmmcSavedState *state) {
    QDict *dict = qdict_new();
    QList *groups = qlist_new();

    for (uint32_t group = 0; group < state->groups_count; group++) {
        if (test_bit(group, state->protected_groups))
            qlist_append_int(groups, group);
    }
    qdict_put_bool(dict, "temporary", (state->csd_flags & SDMMC_CSD_TMP_WRITE_PROTECT) != 0);
    qdict_put_bool(dict, "permanent", (state->csd_flags & SDMMC_CSD_PERM_WRITE_PROTECT) != 0);
    qdict_put(dict, "groups", groups);
    return dict;
}

bool sdmmc_state_save(const SdmmcSavedState *state, const char *path, Error **errp) {
    g_autoptr(QDict) root = qdict_new();
    g_autoptr(GString) password = g_string_new(NULL);
    g_autoptr(GError) error = NULL;
    uint32_t file_format = extract32(state->csd_flags, SDMMC_CSD_FILE_FORMAT_SHIFT, 2);
    file_format |= (state->csd_flags & SDMMC_CSD_FILE_FORMAT_GROUP) != 0 ? BIT(2) : 0;

    for (size_t i = 0; i < state->password_size; i++)
        g_string_append_printf(password, "%02x", state->password[i]);
    qdict_put_str(root, "password", password->str);
    qdict_put(root, "write_protect", sdmmc_state_encode_write_protect(state));
    qdict_put_bool(root, "copy", (state->csd_flags & SDMMC_CSD_COPY) != 0);
    qdict_put_int(root, "file_format", file_format);

    g_autoptr(GString) json = qobject_to_json_pretty(QOBJECT(root), true);
    if (!g_file_set_contents_full(path, json->str, json->len, G_FILE_SET_CONTENTS_NONE, 0666, &error)) {
        error_setg(errp, "cannot write card state '%s': %s", path, error->message);
        return false;
    }
    return true;
}

static bool sdmmc_state_decode_password(SdmmcSavedState *state, const QDict *root, Error **errp) {
    const char *text = qdict_get_try_str(root, "password");
    size_t length = text ? strlen(text) : 0;

    if (!text || length % 2 != 0 || length > 2 * SDMMC_PASSWORD_SIZE_MAX ||
        strspn(text, "0123456789abcdefABCDEF") != length) {
        error_setg(errp, "'password' must contain 0 to %d hex bytes", SDMMC_PASSWORD_SIZE_MAX);
        return false;
    }

    state->password_size = length / 2;
    for (size_t i = 0; i < state->password_size; i++)
        state->password[i] = (g_ascii_xdigit_value(text[2 * i]) << 4) | g_ascii_xdigit_value(text[2 * i + 1]);
    return true;
}

static bool sdmmc_state_decode_flag(
    SdmmcSavedState *state,
    const QDict *dict,
    const char *key,
    uint8_t flag,
    Error **errp
) {
    QBool *value = qobject_to(QBool, qdict_get(dict, key));

    if (!value) {
        error_setg(errp, "'%s' must be true or false", key);
        return false;
    }
    state->csd_flags |= qbool_get_bool(value) ? flag : 0;
    return true;
}

static bool sdmmc_state_decode_groups(SdmmcSavedState *state, const QDict *write_protect, Error **errp) {
    QList *groups = qobject_to(QList, qdict_get(write_protect, "groups"));
    const QListEntry *entry;

    if (!groups) {
        error_setg(errp, "'groups' must be a list");
        return false;
    }
    QLIST_FOREACH_ENTRY(groups, entry) {
        QNum *number = qobject_to(QNum, qlist_entry_obj(entry));
        uint64_t group;

        if (!number || !qnum_get_try_uint(number, &group) || group >= state->groups_count) {
            error_setg(errp, "'groups' must contain numbers below %u, the group count of this card",
                state->groups_count);
            return false;
        }
        set_bit(group, state->protected_groups);
    }
    return true;
}

static bool sdmmc_state_decode(SdmmcSavedState *state, const QDict *root, Error **errp) {
    QDict *write_protect = qobject_to(QDict, qdict_get(root, "write_protect"));
    int64_t file_format = qdict_get_try_int(root, "file_format", -1);

    if (!write_protect) {
        error_setg(errp, "'write_protect' must be an object");
        return false;
    }
    if (file_format < 0 || file_format >= SDMMC_FILE_FORMATS) {
        error_setg(errp, "'file_format' must be 0 to %d", SDMMC_FILE_FORMATS - 1);
        return false;
    }

    state->csd_flags = extract32(file_format, 0, 2) << SDMMC_CSD_FILE_FORMAT_SHIFT;
    state->csd_flags |= (file_format & BIT(2)) != 0 ? SDMMC_CSD_FILE_FORMAT_GROUP : 0;
    return sdmmc_state_decode_password(state, root, errp) &&
        sdmmc_state_decode_flag(state, root, "copy", SDMMC_CSD_COPY, errp) &&
        sdmmc_state_decode_flag(state, write_protect, "temporary", SDMMC_CSD_TMP_WRITE_PROTECT, errp) &&
        sdmmc_state_decode_flag(state, write_protect, "permanent", SDMMC_CSD_PERM_WRITE_PROTECT, errp) &&
        sdmmc_state_decode_groups(state, write_protect, errp);
}

static bool sdmmc_state_parse(SdmmcSavedState *state, const char *json, Error **errp) {
    QObject *object = qobject_from_json(json, errp);
    if (!object)
        return false;

    g_autoptr(QDict) root = qobject_to(QDict, object);
    if (!root) {
        error_setg(errp, "the file must contain a JSON object");
        qobject_unref(object);
        return false;
    }
    return sdmmc_state_decode(state, root, errp);
}

bool sdmmc_state_load(SdmmcSavedState *state, const char *path, Error **errp) {
    ERRP_GUARD();
    g_autofree char *json = NULL;
    g_autoptr(GError) error = NULL;

    if (!g_file_get_contents(path, &json, NULL, &error)) {
        error_setg(errp, "cannot read card state '%s': %s", path, error->message);
        return false;
    }
    if (!sdmmc_state_parse(state, json, errp)) {
        error_prepend(errp, "invalid card state '%s': ", path);
        return false;
    }
    return true;
}
