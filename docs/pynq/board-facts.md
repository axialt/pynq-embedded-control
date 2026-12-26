# What the board actually is

> Copied from team 32 on 5 December 2026 (their board notes from 12 September onwards), with
> their own lab sessions left out. Anything about frames, Bus 4/5/6, `link_test` or `common/` is
> about team 32's protocol, not ours. The board facts (image, libpynq, UART, clock, boot, I2C)
> are the same for every course board.

First boot of our PYNQ-Z2, 12 September 2026, over the micro USB console and then over
ethernet. Everything below was read off the board or out of the bitstream description, not
taken from a datasheet, so it can be cited in the design document. The card was already
flashed when it arrived; it did not need writing.

## Image and hardware

| | |
|---|---|
| SD image | 5EWC0-2023 version 0.2.0, TU/e, `/boot/REVISION` |
| PYNQ release | 2022_10_22, based on Ubuntu 22.04 |
| kernel | 5.15.19-xilinx-v2022.1, armv7l (32 bit) |
| cores / RAM | 2 / 493 MB usable |
| rootfs | grew to 29 GB on first boot by itself, 21 % used |
| bitstream | `/boot/io0.2.0.bit`, loaded at boot by `/boot/boot.py`, FPGA manager reports `operating` |
| PL version | `sudo /boot/read-version` gives 00.02.00 |
| gcc | 11.2.0 |

## What is in the bitstream

Read from `/boot/io0.2.0.hwh`, which is the Vivado description of the overlay and lists every
IP core with the parameters it was synthesised with.

| core | count | instances |
|---|---|---|
| `axi_uartlite` | 2 | `axi_uartlite_0`, `axi_uartlite_1` |
| `pwm` | 6 | `pwm_0` to `pwm_5` |
| `axi_iic` | 2 | `axi_iic_0`, `axi_iic_1` |
| `xadc_wiz` | 1 | the ADC |
| `io_switch` | 1 | the switchbox that maps cores onto the header pins |
| `axi_timer` | 2 | |
| `axi_gpio` | 1 | |
| `axi_quad_spi` | 2 | |
| `intc` | 1 | interrupt controller |
| `audio_codec_ctrl` | 1 | |

Six PWM channels, not five. The AXI clock is 100 MHz.

## The UART question is answered

This was the biggest open unknown in `communication/protocol.md`: the note said the baud rate
is fixed in the bitstream and not documented, and the timing tables carried a 9600 column and
a 115200 column because we did not know which one applied. Both `axi_uartlite` cores were
synthesised with

    C_BAUDRATE   9600
    C_DATA_BITS  8
    C_USE_PARITY 0

so both UARTs are **9600 8N1** and cannot be changed from software; the baud rate is in the
bitstream, and the bitstream is fixed by the course. A byte is therefore 10 bits and 1.04 ms,
which is exactly what the protocol assumed.

What follows for the protocol:

- With one driver per net (21 September, `protocol.md` draft 2) the busiest wire carries
  14 bytes per 100 ms, 14.6 % busy, and the worst sensor to motor latency is about 225 ms.
- The tick can be 85 ms late before the 16 byte receive FIFO loses a byte, because one frame
  per period per net is at most 14 bytes. The 5 ms tick of draft 1 is history.
- T2 drops from a measurement we depend on to a confirmation: 208.3 us per bit on the scope.

Still unknown, and still first-lab work: whether Bus 4, 5 and 6 are continuous between the
four slots. The wired-AND level question went with the shared wire.

## Getting on the board

The board runs a DHCP server on eth0 and holds 10.43.0.1 and 10.43.0.10. Plug the USB-C
ethernet adapter straight into it and the Mac gets a 10.43.0.x lease with no configuration;
ours came up as 10.43.0.11, 0.5 ms round trip. There is an `ssh pynq` entry in
`~/.ssh/config` and the public key is in `authorized_keys`, so no password.


The micro USB gives two serial ports, `/dev/cu.usbserial-1234_tul0` and `tul1`. `tul1` is the
Linux console at 115200 8N1, auto logged in as `student`. Use it when the network is not up
yet; it also shows the whole boot.

Two warts worth knowing.

- The clock is nearly four years behind on every boot. The Zynq has no battery, the board has
  no route to the internet, so it comes up in October 2022 and `make` then complains about
  files from the future and skips rebuilds. Fix it right after boot:
  `ssh pynq "sudo date -u -s '$(date -u +'%Y-%m-%d %H:%M:%S')'" && ssh pynq "sudo fake-hwclock save"`.
  Timing inside our code is unaffected, it runs off the monotonic clock, but test logs and
  incremental builds are not.
- `/boot/startup.sh` shipped with an `if` block whose only content is commented out, a real
  bash syntax error at line 46. Fixed by running `bin/upgrade-sdcard-image.sh` from libpynq,
  see below.

## libpynq, installed and checked

Installed on 12 September from `libpynq-5EWC0-2023-v0.2.6.zip`. Built in 38 seconds,
`build/lib/libpynq.a` is 1.8 MB. Findings worth keeping:

- **It is MIT licensed.** The `LICENSE` file in the zip grants the right to use, copy, modify,
  merge, publish and distribute. The "personal student use only, will be prosecuted" line is a
  footer on the website, not the licence on the code. `library/audio` and `library/i2cps` are
  Xilinx 2016, `external/scpi-parser` is BSD 2-Clause; all permissive. So we may modify it and
  we could legitimately commit it.
- **Full source, 941 files.** Upstream is `gitlab.tue.nl:rock-your-pynq-baby/pynq-io-library`,
  commit 411a147.
- **The version skew is a non-issue.** `library/version.c` only calls `pynq_error` when the
  *major* versions differ, and only prints an INFO line when the library *minor* is greater
  than the bitstream's. Library 0.2.6 against bitstream 0.2.0 is major 0 against major 0 and
  minor 2 against minor 2, and the patch is never compared. `bin/compatibility-check` prints
  the two versions and exits 0 with no warning at all. The 0.2.1 fallback is not needed.
- `bin/upgrade-sdcard-image.sh` has been **run**, and it was not optional. The run-on-boot page
  says that on SD image 5EWC0-2023-v0.2.0, which is ours, you must install libpynq 0.2.6 or
  later and run that script before a program can be started at boot. It does not touch the
  bitstream; it replaces `/boot/cat-display` and `/boot/startup.sh` and drops a
  `/home/student/startup.sh`. It also fixed the syntax error in the stock `/boot/startup.sh`:
  `bash -n` failed on it before and passes now.
- The build system expects applications to sit at `libpynq-*/applications/<name>/`, because
  `shared.mk` hardcodes `PROJECT_ROOT:=../../`, and it always names the binary `main`. Our
  `common/` is shared between four board programs and the laptop simulation, which that layout
  does not allow, so our firmware and hardware tests compile against `build/lib/libpynq.a`
  directly and keep our own tree. Note `shared.mk` defaults to `-O0` and does not use
  `-Werror`; ours uses `-O2 -Werror`, which is how the LCD line buffer overflow in `main.c`
  was found.
- Binaries need `sudo setcap cap_sys_rawio+ep`, which is how they reach `/dev/mem`. Both our
  Makefiles do it.

### Other libpynq versions are not worth chasing

5EID0-2023-v3.0.0 is the same codebase two years newer, and its UART API is **identical**:
the same seven calls, no buffering, no timeouts, no baud control, nothing to back-port for the
protocol. Its new modules are Audio, which 0.2.6 already has in source, plus PULSECOUNTER and
STEPPER. Those need IP blocks that our bitstream does not contain; we enumerated the overlay
and there is no pulse counter and no stepper in it. A newer library never adds hardware, it
only exposes what the bitstream already has, so this is the general rule: the bitstream is the
ceiling.



## What already runs on the board

The whole communication stack is plain C99 and needs no libpynq. Copied over with rsync and
built on the board with `-Wall -Wextra -Werror`, no warnings, and both suites pass with the
same numbers as on the Mac:

    frame_test   7 checks, crc16 of 123456789 is 0x29B1
    node_test    9 checks, cmd period 200.0 ms, worst latency 208 ms

That is the first time the stack has run on 32 bit ARM, so the byte order, the integer widths
and the `uint32_t` millisecond arithmetic are all confirmed on the real target and not only on
the laptop.

Since libpynq went on, two more things run on the real hardware.

`submodules/communication/firmware/main.c`, the Demo 1 program, builds against libpynq and
runs. Eight seconds as node 3, the master, with no other boards present: no crash, so
`pynq_init`, the switchbox, UART0, the ADC, the PWM and the display all initialise on real
hardware.

`submodules/communication/tests/pins_test.c` checks the routing design A depends on. It sets
AR0 to `SWB_UART0_RX` and AR1 to `SWB_UART0_TX`, reads both back, resets the switchbox and
sets them again. Four checks, all pass, and `uart_init(UART0)` then reports an empty receive
FIFO and space to send. **The switchbox is no longer a risk to design A.**

## The whole codebase on the board, 12 September

Every Makefile in `work/` builds natively on the board with `-Wall -Wextra -Werror`, and every
suite runs. Results are the same as on the Mac except where noted.

| suite | result |
|---|---|
| `frame_test` | 7 ok, crc16 of 123456789 is 0x29B1 |
| `node_test` | 9 ok, cmd period 200.0 ms, worst latency 208 ms |
| `hb_test` | all ok, ECG exact at 60 to 240 bpm |
| `motor_test` | all ok |
| `algo_test` | all ok, figure 4 matrix solved in 131 s |
| `cry_test` | 4 ok, 1 FAIL, the known noise immunity gap |
| `sim` 200 runs | **200 of 200 calmed, 100 %**, 8.00 kept steps, 0.81 reverts, mean 235 s, max 390 s |

That Monte Carlo number is worth keeping: against the 600 s the rubric allows, the algorithm
finishes in 235 s on average and 390 s at worst, over 200 runs, on the real processor.

The crying median comes out 48 on the board against 47 on the Mac. That is armv7 VFP rounding
against arm64, one part in fifty on a median of a thousand windows, and it changes no
conclusion. Worth knowing that the two machines are not bit identical on floating point.

### A trap to avoid

`rsync` will happily copy a Mac built `frame_test` onto the board, where it looks newer than
its source, so `make` says "up to date" and running it gives `Exec format error`. Binaries
must never be synced. `tooling/pynq.sh` now excludes `main`, `*_test`, `*.o` and `*.d` from
the sync, and `pynq.sh clean` deletes every binary on the board when in doubt.

## The UART, end to end on real hardware

With a single jumper from AR0 to AR1, `tests/loopback_test.c` puts the real framing stack on a
real wire: `frame_encode`, `link_send`, the UART transmitter, the pin, the UART receiver,
`link_recv` and `decoder_feed`, with the CRC checked on bytes that physically left the board.
200 frames of one to five pairs, all three frame types, and `0xA5` forced into the payload
every seventh frame to exercise the resync path.

    ok   loopback present, first frame returned
    ok   200 of 200 frames returned byte for byte, 0 lost, 0 wrong
    ok   decoder: ok 200, bad crc or length 0, resyncs 0
    ok   2440 bytes in 2.64 s, 923 bytes/s, model says 960 at 9600 8N1

Zero resyncs, which is the interesting number: the decoder never once mistook a payload `0xA5`
for a frame start on real hardware. 923 bytes/s against the 960 the model predicts is the
turnaround, the test waits for each frame to come back before sending the next.

This closes everything about design A that one board can close. What is left needs the
backbone and more than one board: which Bus lines are shared, and the wired-AND level through
the shield's protection diode.

## Run on boot, which Demo 1 needs

Every board has to start its program when the backbone is powered, with nobody logged in. The
mechanism, now in place:

1. `bin/upgrade-sdcard-image.sh` from libpynq 0.2.6. Required on our image version, done.
2. Uncomment the executable line in `/home/student/startup.sh`. No login is needed for it to
   run.
3. `killall <executable>` over ssh stops it.

One trap the page calls out: use **absolute paths** for the font file, otherwise the display
fails to load it at boot. Ours would be
`/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT`.

## Internet on the board, and a warning for the whole team

The board is a DHCP server by default, which is why plugging it into the Mac just works. It can
instead be a DHCP client and borrow the laptop's connection: with the **board powered off**,
turn on macOS Internet Sharing from WiFi to the ethernet adapter, then power the board up.
Internet sharing can only be switched while the board is off, or the connection is lost.

Two warnings from the course page worth passing to everyone:

- Disable internet sharing before using the board at the university; TU/e's authenticated
  networks block it.
- **Never plug the PYNQ into a TU/e network socket. It disables the socket.** That follows from
  the board running its own DHCP server, and it is the kind of thing that gets noticed.

Giving the board internet would also fix the clock for free, since NTP would work.

## Diagnosing a dead link

`sudo mii-tool eth0` on the board. "eth0 no link" means the ethernet is not up. The
troubleshooting page also notes the first boot can take up to five minutes while the filesystem
decompresses, which ours did not need because the card came pre-expanded.

## I2C needs a group, on every board

`/dev/i2c-1` is `root:i2c` and `student` is not in that group on a fresh image, so libpynq's
whole IIC library, and the audio codec with it, fails with "unable to set I2C 1" and aborts.
Fix once per board:

    sudo usermod -aG i2c student

Ours is done. Any teammate who touches IIC will hit this first.

