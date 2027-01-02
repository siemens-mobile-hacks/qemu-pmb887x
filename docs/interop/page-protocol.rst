.. SPDX-License-Identifier: GPL-2.0-or-later

=====================
Page display protocol
=====================

``-display page`` lets a user interface in another process drive the
display and the keys of a machine over one character device::

  qemu-system-arm -M <machine> ... \
      -display page,chardev=pg -chardev socket,id=pg,path=<socket>

The stream carries framed binary messages: the parts of the screen that
changed, key edges timed in guest time, a status record, and commands.

Lifecycle
---------

- QEMU sends ``HELLO`` from display init, after machine init and before it
  looks for a graphic console.  A host can read a binary's caps from a
  ``-machine none`` run.  ``STATUS`` follows ``HELLO`` there as anywhere,
  and so does ``FB`` of the monitor's text console unless the run also has
  ``-monitor none``.
- The caps are decided once, at ``HELLO``.  A command whose cap is clear is
  ignored.
- When the stream closes, QEMU exits as on ``QUIT``, ``-no-shutdown`` or
  not, so a host that died leaves no emulator behind.

A host that listens where other processes can connect, such as a loopback
TCP port, names a secret object in ``token-secret``::

  -object secret,id=tok,data=<token> \
  -display page,chardev=pg,token-secret=tok

``HELLO`` then ends with the secret's bytes (at most 256), and the host
drops a connection whose ``HELLO`` does not end with them.

``-chardev page-serial,id=<id>`` sends what the guest writes to it as
``CHAN 0``, for ``-serial chardev:<id>``; input to it is ignored.  Output
written before ``HELLO`` (up to 1 MiB) is kept and sent right after it.

Framing
-------

Every message is::

  u32 length    the bytes that follow: type and payload
  u8  type
  ... payload

All integers are little-endian.  ``length`` is at most 1 MiB: QEMU skips a
message of length 0 or over 1 MiB, warns once, and goes on with the next.
A receiver skips a message of a type it does not know.

When more than 8 MiB of QEMU's output is unsent, the host has stopped
reading: ``STATUS``, ``CHAN 0`` and ``REC_AUDIO`` are dropped until the
backlog drains.
Relay bytes (``CHAN 1``) wait for room instead, and ``FB`` is paced by
credits.

QEMU to host
------------

======  =============  ====================================================
Type    Name           Payload
======  =============  ====================================================
0x01    ``HELLO``      ``u16 version`` (1), ``u16 0``, ``u32 caps``
                       [, the token's bytes]
0x02    ``FB``         ``u16 width``, ``u16 height`` (the console),
                       ``u16 x``, ``u16 y``, ``u16 w``, ``u16 h`` (the
                       rectangle), then ``w * h`` pixels as ``u32``
                       ``0x00RRGGBB``, rows packed
0x03    ``STATUS``     the 64-byte record below
0x04    ``CHAN``       ``u8 channel`` (0 serial, 1 relay), then the bytes
0x05    ``REC_AUDIO``  ``u32 frequency``, ``u16 channels``, ``u16 flags``,
                       then S16LE interleaved frames
======  =============  ====================================================

``HELLO`` comes first.  A reader takes its first 8 bytes and ignores what
follows them.

Caps
~~~~

======  ==============  ===================================================
Bit     Name            Meaning
======  ==============  ===================================================
0x0001  ``KEYS_TIMED``  ``KEY``'s ``after_us`` is honoured, and ``STATUS``
                        reports the keys handed to the guest
0x0002  ``ACCESSORY``   ``ACCESSORY`` plugs a profile of the board's
                        accessory connector
0x0004  ``CARD``        a memory card: ``CARD`` and ``STATUS``'s card
                        fields
0x0008  ``MIC``         a mic: ``MIC``
0x0010  ``RELAY``       a GSM relay link: ``CHAN 1`` and ``CHAN_OPEN``
0x0020  ``GSM_STATE``   ``STATUS``'s ``gsm_state``
0x0040  ``BANKED``      ``STATUS``'s ``banked``
0x0080  ``HALTS``       ``STATUS``'s ``halts``
0x0100  ``MUTE``        ``MUTE``
0x0200  ``REC_AUDIO``   ``REC`` and ``REC_AUDIO``
0x0400  ``PAUSE``       ``PAUSE``
0x0800  ``CAMERA``      ``CAMERA`` and ``STATUS``'s ``camera``
======  ==============  ===================================================

Bits 0x0004 to 0x0080 are features beyond the display and the keys.  Other
trees that speak this protocol implement them, so it has messages for them;
QEMU sets them only when the build registers those features
(``PageFeatures`` in ``ui/page.h``), and they are clear otherwise.

``FB``
~~~~~~

QEMU sends ``FB`` only while it holds a credit.  It starts with 2, spends
one per ``FB`` and gets them back through ``FB_CREDIT``.  Without a credit
it merges what changed into one rectangle and sends that when a credit
comes.

The first ``FB`` after the console is created or resized covers all of it.
A rectangle that would make a message over 1 MiB goes as bands of whole
rows, one ``FB`` per credit.  A console wider or taller than 65535 pixels
is not sent.

QEMU polls the console every 16 to 500 ms: the interval halves while the
picture changes and doubles while it does not, for a display model that
redraws only when polled.

``STATUS``
~~~~~~~~~~

A 64-byte record, sent at most every 20 ms when a field changed, and at
once when the key queue drains or a command has been applied.

======  =====================  ============================================
Offset  Field                  Meaning
======  =====================  ============================================
0       ``i64 vclock_ns``      ``QEMU_CLOCK_VIRTUAL``
8       ``u64 fb_updates``     console blits so far
16      ``u64 halts``          idle halts; 0 without ``HALTS``
24      ``i64 key_last_at``    guest time in ns the last key edge was handed
                               to the guest
32      ``u32 key_seq_done``   every ``KEY`` up to this ``seq`` has been
                               handed to the guest or dropped
36      ``u32 cmd_seq_done``   ``seq`` of the last ``ACCESSORY`` or ``CARD``
                               applied, or ignored for a clear cap
40      ``i32 card[4]``        the card's state; -1, 0, 0, 0 without ``CARD``
56      ``i32 gsm_state``      the cell's state; -1 without ``GSM_STATE``
60      ``u8 banked``          0 without ``BANKED``
61      ``u8 camera``          0x1 the guest's camera is on, 0x2 it has used
                               the last picture; 0 without a
                               ``videodev-page`` object
62      ``u8[2]``              0
======  =====================  ============================================

``key_seq_done`` is the ``seq`` of the last edge handed over while edges
are queued, and of the last ``KEY`` received once none is.  A host counts
its queued keys as the last ``seq`` it sent minus ``key_seq_done``.

``REC_AUDIO``
~~~~~~~~~~~~~

The mixed output of the default audio backend, 44100 Hz stereo, while
``REC`` is on.  Frames come only while the guest's output voice runs; a gap
is silence.
Flag 0x1, ``END``, says that the output voice stopped once its queue
played out, and comes with no frames.  A host that plays the stream plays a
short sound out on it instead of waiting for more.

Host to QEMU
------------

======  ===============  ==================================================
Type    Name             Payload
======  ===============  ==================================================
0x81    ``KEY``          ``u32 seq``, ``u32 linux_keycode``, ``u8 down``,
                         ``u8[3] 0``, ``i32 after_us``
0x82    ``FB_CREDIT``    ``u32 count``
0x83    ``QUIT``         none: QEMU exits, as on QMP's ``quit``
0x84    ``ACCESSORY``    ``u32 seq``, then a profile name of the board's
                         accessory connector (ASCII, under 64 bytes)
0x85    ``CARD``         ``u32 seq``, ``u8 op``, ``u8[3] 0``, then a path
0x86    ``MIC``          S16LE mono samples at 8 kHz
0x87    ``MUTE``         ``u8 on``
0x88    ``CHAN``         ``u8 channel``, then the bytes
0x89    ``CHAN_OPEN``    ``u8 channel``, ``u8 open``
0x8A    ``REC``          ``u8 on``
0x8B    ``PAUSE``        ``u8 on``
0x8C    ``CAMERA``       ``u16 width``, ``u16 height``, ``u16 y``,
                         ``u16 rows``, then ``width * rows`` RGB triplets
======  ===============  ==================================================

``CARD``, ``MIC``, ``CHAN`` and ``CHAN_OPEN`` belong to the features of
caps 0x0004 to 0x0020 and are ignored without them.

``KEY``
~~~~~~~

``seq`` goes up by one per ``KEY``.  ``after_us`` -1 hands the edge to the
guest at once; otherwise it goes when that many microseconds of guest time
have passed since the edge before it was handed over, however fast the
host runs the guest.  An edge that arrives late goes at once, and the ones
after it keep their spacing from it.  While the guest is stopped, edges
wait until it runs again.

Keys sent before the machine exists are dropped, and so are edges beyond
the 256 that can wait.

``MUTE``
~~~~~~~~

Every mixing-engine output plays silence in place of the mix, at the same
rate.  A voice opened with ``mixing-engine=off`` is not covered.
``REC_AUDIO`` still gets the mix.

``REC``
~~~~~~~

A capture of the default audio backend, the one the board's sound plays
through, sent as ``REC_AUDIO`` until ``REC`` off.

``PAUSE``
~~~~~~~~~

``PAUSE`` on stops the guest as QMP's ``stop`` does, and guest time with
it.  ``PAUSE`` off starts a guest that ``PAUSE`` stopped, and nothing else.
Both send a ``STATUS`` at once, as other commands do, even when no field
changed: on ``PAUSE`` on it carries the stopped clock, and on ``PAUSE`` off
the clock the guest starts from.  Paused, QEMU sends no periodic ``STATUS``
and stops the console poll until ``PAUSE`` off.  A command applied while
paused still gets its ``STATUS``.

``CAMERA``
~~~~~~~~~~

A picture for the guest's camera, taken with ``-object videodev-page,id=ID``
on a board whose sensor reads a videodev.  A picture over the message limit
goes as bands of whole rows, from the top and in order; it reaches the guest
when the last row is in, and a band out of order drops it.  No side is over
2048 pixels, and QEMU scales the picture and crops it to the sensor's shape.

``STATUS``'s ``camera`` says when to open the host's camera and when to
close it.  A host sends the next picture once 0x2 is set: the guest shows the
last one until then, and pictures it has no time for are only copied.
