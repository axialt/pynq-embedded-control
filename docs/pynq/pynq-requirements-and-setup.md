# The PYNQ: what is actually required, and how we set it up

> Copied from team 32 on 5 December 2026. The board, shield, submodule board and backbone are the same for every team; pin allocations and protocol choices in it are team 32's, not ours.

Researched 12 September 2026 from the course documents in `project/docs/course/`, from
https://pynq.tue.nl, and from the board itself. The communication lead owns the protocol and
therefore the PYNQ setup for the team. Everything here is sourced, because several of the
things "everybody knows" about this board turn out not to be written down anywhere, and two
of them are wrong.

## 1. What the course actually requires

Only one paragraph in the whole course set constrains the platform. Main Document, Section
4.1 Hardware setup, PYNQ:

> To operate the baby, C code is to be written, which will run on the PYNQ (more
> specifically, the PYNQ Z2) board. [...] More information about how to set up the PYNQ board
> can be found on https://pynq.tue.nl, or on Oncourse. It is not allowed use a different board
> or programming language for this project.

So the hard requirements are exactly two:

1. The board is a PYNQ-Z2.
2. The language is C.

That is all. The word "libpynq" does not appear in any of the ten course PDFs. Neither does
"Visual Studio Code", "VS Code", "SSH" or the name of any editor. The setup is delegated
wholly to pynq.tue.nl, and that site is instructions, not rules.

The Study Guide adds only a reading reference, Kernighan and Ritchie. There is no prescribed
toolchain, no prescribed library, no prescribed IDE.

## 2. Is libpynq required?

**Not formally, and the official site says so in as many words.** The "Write and run
Applications" page has you write `hello.c` in `/home/student`, compile with `gcc hello.c -o
hello` and run `./hello`, and describes this as programming "like programming on your laptop
or any other computer". libpynq appears only afterwards, as the way "to access the PYNQ
board's input/output".

**In practice we need it anyway, and here is the honest reason.** Everything RYB does is
input and output: the UART for the backbone, the LCD for the display requirement, PWM for the
motors, the ADC for the heartbeat and the microphone. So the question is only whether we would
write that layer ourselves.

Partly we could. The peripherals are ordinary memory-mapped AXI cores and `/boot/startup.sh`
makes `/dev/mem` world read/write (`crw-rw-rw-`), so any program can map them. Read off our
board:

| core | base address |
|---|---|
| `axi_uartlite_0` | 0x42C00000 |
| `axi_uartlite_1` | 0x42C10000 |

AXI UARTLite is a four-register Xilinx core with a published register map (RX FIFO, TX FIFO,
status, control), so a send and receive path is perhaps forty lines of `mmap` and volatile
reads.

Getting those UART signals out to pins AR0 and AR1 goes through `io_switch_0`, the switchbox,
which is TU/e's own IP. I first wrote here that its register map is unpublished; that was
wrong. Reading the zip settled it: libpynq ships as full source under MIT, so
`library/switchbox.c` is the register map. There is no part of this we could not reimplement.

Conclusion: use libpynq anyway, for the ordinary reason that it works and reimplementing a
correct MIT-licensed library is not how to spend the weeks before Demo 1. But the dependency
is soft in every direction that matters. We have the source, we may modify it, and if it ever
does the wrong thing we can patch it or go under it.

## 2b. What libpynq actually gives us

Sixteen modules. The ones that matter to us, with what we would otherwise write ourselves:

| module | what it is | who needs it |
|---|---|---|
| UART | `uart_init/send/recv/has_data/has_space/reset_fifos/destroy` on the two UARTLite cores | comms, the backbone |
| I/O Switchbox | `switchbox_set_pin(pin, type)`, run-time remapping of which core reaches which header pin | comms, and everyone else |
| Display | TFT LCD driver, `display_init`, `displayDrawString`, `displayDrawFillRect` | the LCD requirement on every board |
| PWM | `pwm_init`, `pwm_set_duty_cycle`, six channels | motor drivers |
| ADC | `adc_read_channel_raw` on A0 to A5 | heartbeat and crying |
| GPIO | direction and level on the AR pins | everyone |
| IIC, Interrupt, LED, Button, Font, Logging, Utility, Versioning, ARM MMIO | the rest | mostly unused by us |

Two details worth having read.

**There is no baud rate function.** The whole UART API is the seven calls above and not one of
them takes a speed. That is independent confirmation of what we read out of the bitstream: 9600
8N1 is not a default that software can change, it is synthesised into the hardware.

**The switchbox documentation's own example maps UART0 to IO_AR0 and IO_AR1**, which are exactly
the two pins design A in `communication/protocol.md` picked. The constants are `SWB_UART0_TX`
(0x02) and `SWB_UART0_RX` (0x03). So the pin choice we reasoned our way to is the documented
one, which is a good sign for the first lab.

**How much of our code depends on it.** Three files out of thirty: `hal_pynq.c`, `link_uart.c`
and one comment in `hal.h`. About 200 lines of roughly 3000. Everything else, the framing, the
node engine, the signal table, the trends, and all four submodule algorithms, is plain C99 with
no board in it. That is why the whole stack compiles and passes its tests on the Mac and on the
board today with no libpynq present, and it is the reason a libpynq problem would be an
annoyance rather than a crisis.

## 2c. Should we run our own distro instead?

No, and the reason is the processor, not preference.

The Zynq-7020 on this board is a dual Cortex-A9: `CPU architecture: 7`, `armhf`,
`getconf LONG_BIT` says 32. **ARMv7 has no 64-bit mode.** So the one thing that would actually
be worth having from a different distro, an arm64 userspace with a current toolchain and a
working VS Code Remote-SSH server, is not obtainable on this hardware by any means. Whatever we
install, it is 32-bit ARM and Remote-SSH still has no server build.

What the TU/e image is actually giving us, item by item:

- `io0.2.0.bit`, the FPGA overlay. This is the entire reason the board has a UART, PWM, an ADC
  or a switchbox at all. Without a bitstream the programmable logic is empty. It is TU/e's own
  Vivado design and we cannot rebuild it, but it is just a file and we already have it.
- `image.ub`, the kernel and device tree, which is what declares the UIO devices the overlay
  hangs off.
- `boot.py`, which loads the overlay at every boot.
- `cat-display`, `scpi`, `read-version`, and a DHCP server on eth0 that is the reason plugging
  ethernet into a laptop just works.

So a different distro means rebuilding a Zynq-7020 kernel and device tree, arranging to load
the same bitstream at boot, recreating the UIO mappings, and then still needing libpynq for the
switchbox. Days of work, to arrive at the same 32-bit userspace with the same peripherals and
the same Remote-SSH problem.

The userspace we have is Ubuntu 22.04 with gcc 11.2 and C99 support that is far beyond what we
need. There is nothing in our code that a newer distro would compile better.

The one real irritation, the clock resetting to 2022 on every boot, is a missing RTC battery
and no route to the internet. That is a hardware fact and no distro fixes it either.

## 3. libpynq version, and a version trap to avoid

For 5EWC0 the versions published are:

| thing | latest | date |
|---|---|---|
| SD card image | 5EWC0-2023-v0.2.0 | image page marks it "Latest release" |
| libpynq | 5EWC0-2023-v0.2.6 | 2023-10-24, "adds IIC and run-on-boot support" |

Both are on the TU/e SharePoint behind a TU/e login, which is why this one is for the team lead to
fetch and cannot be automated.

**Settled, and it is a non-issue.** I worried about this before reading the source. The check
in `library/version.c` fails only when the *major* versions differ, and merely prints an INFO
line when the library *minor* is greater than the bitstream's; the patch number is never
compared at all. Library 0.2.6 against bitstream 0.2.0 is major 0 against major 0, minor 2
against minor 2. `bin/compatibility-check` on our board prints both versions and exits 0 with
no warning of any kind.

No fallback version is needed. 0.2.6 is the one to have.

### The links, for the TU/e account

| what | file | link |
|---|---|---|
| SD image (only if reflashing) | `sdcard-5EWC0-2023-v0.2.0.img.zip`, 1.8 GB | https://tuenl-my.sharepoint.com/:u:/g/personal/k_g_w_goossens_tue_nl/Eci2UFIRGiFKpqI7c05bQocB7kIQXWWZQabbsRR6t6TsfA?e=D0Lp0a |
| libpynq, the one we want | `libpynq-5EWC0-2023-v0.2.6.zip` | https://tuenl-my.sharepoint.com/:u:/g/personal/k_g_w_goossens_tue_nl/ETgPb62RF4tCiMRIfQYreUkBFWjQqxGKiDysiN6SHekAxw?e=B81wWn |
| libpynq fallback | `libpynq-5EWC0-2023-v0.2.1.zip` | https://tuenl-my.sharepoint.com/:u:/g/personal/k_g_w_goossens_tue_nl/EZkVC64QzpZAq7yzJO4pxw0Bj8cdkN8GOrVwOV0R5PDCcg?e=3aott0 |

The card we have is already this image, so the SD image is only needed to build a spare or to
recover. Drop the libpynq zip anywhere and I will take it from there.

Install, once the zip is on the board:

    unzip -DD -q libpynq-5EWC0-2023-v0.2.6.zip
    cd libpynq-5EWC0-2023-v0.2.6
    make install

## 4. The SD card image

**No, it is not the default PYNQ image.** The stock image from the PYNQ project is a generic
Xilinx/Jupyter image. Ours is TU/e's course build: `/boot/REVISION` reads

    Release 2022_10_22 93ddd21          <- the upstream PYNQ release it is based on
    SD-card image release 5EWC0-2023 version 0.2.0
    Copyright Eindhoven University of Technology (TU/e), 2023.

and it carries things the stock image does not: the `io0.2.0.bit` overlay with our six PWM
channels and two UARTs, `boot.py` which loads that overlay at boot, `cat-display` for the LCD
splash, `scpi`, and a DHCP server on eth0.

**To reflash in future, use exactly the same one: 5EWC0-2023-v0.2.0, 1.8 GB, from the TU/e
SharePoint.** It is the only 5EWC0 image published and it is marked latest. Do not substitute
a pynq.io image; the overlay and therefore every peripheral we use would be gone.

Flashing, on any machine:

    unzip sdcard-5EWC0-2023-v0.2.0.img.zip
    diskutil list                       # identify the card, check it against its size
    diskutil unmountDisk /dev/diskN
    sudo dd if=sdcard-5EWC0-2023-v0.2.0.img of=/dev/rdiskN bs=4m status=progress

Use `/dev/rdiskN`, the raw device, not `/dev/diskN`. The raw device skips the buffer cache and
is roughly ten times faster; with the default block size this is the difference between a few
minutes and most of an hour. Card at least 16 GB, 32 GB preferred; ours is 32 GB.

**Better than reflashing: clone our card.** Once libpynq is installed and a board program
runs, that card is the configured reference. Cloning it to the other three boards gives four
identical boards without four SharePoint trips and four setups, and it survives losing
SharePoint access:

    sudo dd if=/dev/rdiskN of=~/ryb-board-reference.img bs=4m status=progress

Note the first boot already grew the root filesystem from 7.7 GB to fill the card, so a raw
clone is now card-sized rather than 1.8 GB. It compresses well, most of it is zeroes.

## 5. Dev tools: what we have and what is missing

On the board, all present, nothing to install: `gcc` 11.2.0, `make`, `rsync`, `ssh`, Python 3.
On the Mac: `git`, `gh`, `rsync`, `pandoc`, `pdftotext`, the `ryb` venv with `python-docx`.

Missing, and the only thing missing: libpynq.

Access to the board is already set up and needs no repeating:

- The board runs a DHCP server and holds 10.43.0.1. Plug the USB-C ethernet adapter into it and
  the Mac gets a 10.43.0.x lease with no configuration.
- `ssh pynq` works with the key, no password. The site's own instructions stop at the password
  `student`; a key is better and it is what makes unattended `ssh` and `rsync` possible.
- The micro USB gives `/dev/cu.usbserial-1234_tul1`, the Linux console at 115200 8N1, auto
  logged in. That is the one to use when the network is not up or the board will not boot.

## 6. Visual Studio Code and Remote-SSH: the official instructions do not work here

The macOS page tells you to install Microsoft's **Remote - SSH**, **C/C++ extension pack** and
**Makefile tools**, then add to `~/.ssh/config`:

    Host pynq
        HostName 10.43.0.1
        User student

which is exactly the entry we already have. The page also admits its own caveat, that "in some
cases the SSH connection in VSCode through the Microsoft SSH extension is unstable".

There is a larger problem the page does not mention, because it was written when it was not yet
true. Remote-SSH works by installing a VS Code **server** on the board, and it installs the
build matching your local VS Code exactly. The board is `armv7l`, 32-bit ARM, which Microsoft
calls `armhf`, and Microsoft has stopped building the server for it. Checked against the
official update API on 12 September 2026:

| server build | latest available |
|---|---|
| `server-linux-armhf` | **1.122.1** |
| `server-linux-arm64` | 1.137.0 |
| `server-linux-x64` | 1.137.0 |

and asking for specific versions of the armhf server returns 404 for 1.125.0, 1.130.0 and
1.137.0, and 200 only for 1.122.1. Local VS Code here is **1.137.0**, so Remote-SSH will look
for a 1.137.0 armhf server, not find one, and fail to connect. This is not a configuration
mistake and no amount of retrying fixes it.

**Why it looks like it works.** A teammate connected on 12 September and VS Code showed
`SSH: pynq` in the status bar with the Remote Explorer marked connected. It is not working. The
board's own log says why:

    warn  Error resolving initial server version:
          Could not check for update: platform not currently supported: LinuxARM32

and the update API agrees: at that exact commit, `cli-linux-armhf` returns 302 and
`server-linux-armhf` returns 404. Microsoft still ships the **CLI** for 32-bit ARM but not the
**server**, so the CLI copies itself over, starts, and reports a connection, while
`~/.vscode-server/cli/servers` stays empty and no editor session can ever start. It also leaves
several `command-shell` processes running, about 100 MB on a board with 493 MB.

Three ways out, in the order I would pick them.

1. **Do not use Remote-SSH. Edit on the Mac, build on the board.** This is what we already do
   and it is proven: the code lives in `work/`, in git, `rsync -az work/ pynq:~/ryb/`, then
   `ssh pynq 'cd ~/ryb/... && make && ./test'`. The whole communication stack built on the
   board this way with `-Wall -Wextra -Werror` and passed all sixteen tests. It has real
   advantages over Remote-SSH: everything stays in version control on the laptop, nothing is
   only on a card that can be reflashed, and it is not tied to an editor version. The C/C++
   extension and Makefile Tools still work locally for editing.
2. **`SSH FS` (Kelvin Schoofs)** if you want to open files on the board directly. It works over
   SFTP and installs nothing on the board, so the architecture does not matter. Good for a
   quick look at a log, not a replacement for the build loop.
3. **Downgrade VS Code to 1.122.1 and turn off auto-update.** This makes the official
   instructions work as written. It also pins the editor to a version from years ago for the
   whole project, so I would not.

Worth telling the team: the eight others will hit this too, and the failure looks like a
mysterious hang rather than a clear error. Whoever runs Windows or an Intel Mac hits the same
wall, because the constraint is the board's 32-bit ARM, not the laptop.

## 7. Still open

- **The backbone pinout.** Which Bus lines are shared between the four slots is still the
  single most important unknown, and it is not in the course documents: the assembly
  instructions PDF is photographs of screwing the boards together and contains no pin tables.
  So it has to come from tech support or from an ohmmeter. The lab facilities address on the
  first page of that PDF is `<EE-lab-support>`, which is the
  place to ask. The measurement fallback is in `communication/protocol.md` section 11.
- **libpynq downloaded and installed**, with `compatibility-check` run against our 0.2.0
  bitstream, and the result written down either way.
- **The switchbox routing**, whether UART0 really reaches AR0 and AR1. Only answerable once
  libpynq is on the board. If it cannot, that is one of the two conditions in protocol.md for
  moving to design B.
