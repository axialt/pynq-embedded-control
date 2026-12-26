# Setting up: from nothing to a program on your board

Adapted from team 32's setup page. Every step ends with a check, so you know it worked before
you go on. More background on the board: [docs/pynq/](docs/pynq).

| Thing | Value |
| --- | --- |
| board address | `10.43.0.1` |
| login on the board | user `student`, password `<board-password>` |
| libpynq on the board | `/home/student/libpynq-5EWC0-2023-v0.2.6` (version 0.2.6) |
| where a program is built on the board | `~/libpynq-5EWC0-2023-v0.2.6/applications/<module>/` |

## 1. What you need

- A laptop (Windows, macOS or Linux) with `git`, `ssh` and, for the tests, `gcc` and `python3`.
- A PYNQ-Z2 with its safety shield, LCD and SD card, as handed out by the course.
- An Ethernet cable, and a USB Ethernet adapter if the laptop has no port.
- Power for the board: a phone charger or the lab supply. **Not** a laptop USB port, which is
  too weak and makes the board freeze.

## 2. Get the repository and libpynq

```sh
git clone <this repository> RYB-033
cd RYB-033
unzip libpynq-5EWC0-2023-v0.2.6.zip -d vendor/
```

The zip is on the [libpynq page of the course site](https://pynq.tue.nl/general/libpynq/).
`vendor/` is ignored by git: it is only for the compile check and the editor. The real build
happens on the board.

**Check:** `make check` ends with `all programs compile`.

## 3. Set up VS Code

1. Install [VS Code](https://code.visualstudio.com/) with the **C/C++** extension (Microsoft)
   and **SSH FS** (Kelvin Schoofs). Do not use Microsoft's Remote - SSH: it cannot run on this
   board (why: [docs/pynq/pynq-requirements-and-setup.md](docs/pynq/pynq-requirements-and-setup.md), section 6).
2. Open the `RYB-033` folder and copy the example settings:

   ```sh
   mkdir -p .vscode
   cp docs/pynq/vscode-c_cpp_properties.json .vscode/c_cpp_properties.json
   ```

**Check:** Ctrl-click on `#include <libpynq.h>` in any `firmware/` file opens the header. A
red line under it on Windows or macOS is normal and does not affect the build.

## 4. Connect to the board

1. Plug the Ethernet cable from the board to the laptop and switch the board on. Wait until the
   LCD shows the board's details.
2. `ssh student@10.43.0.1`, password `<board-password>`. The first time, type `yes`.

Three rules:

- **Never plug a board into a network socket in the wall at TU/e.** The board hands out
  addresses itself and the university disables the socket.
- One board per Ethernet adapter: every board has the same address.
- When ssh warns `REMOTE HOST IDENTIFICATION HAS CHANGED` after changing boards, run
  `ssh-keygen -R 10.43.0.1` and connect again.

**Check:** the prompt starts with `student@`.

## 5. Prepare the board (once per board)

On the board:

```sh
# 1. No clock battery: it boots years in the past. Set the real date and time, and keep it.
sudo date -s '2026-12-05 14:30'
sudo fake-hwclock save

# 2. libpynq must be built. This should list a file:
ls -l ~/libpynq-5EWC0-2023-v0.2.6/build/lib/libpynq.a
#    If "No such file":
cd ~/libpynq-5EWC0-2023-v0.2.6 && make && cd ~

# 3. Allow a program to start at power-on (needed for the demos):
cd ~/libpynq-5EWC0-2023-v0.2.6 && bin/upgrade-sdcard-image.sh; cd ~
```

From a Mac or Linux laptop the clock can be set in one line:
`ssh student@10.43.0.1 "sudo date -u -s '$(date -u +'%Y-%m-%d %H:%M:%S')'"`.

**Check:** `date` shows today, `libpynq.a` is listed, the upgrade script ends without an error
(`already upgraded` is fine).

## 6. Build and run your module

From the repository root on the laptop:

```sh
tools/to-board.sh crying        # or heartbeat, decision-making, motor-driver
```

It copies `submodules/<module>/firmware/` to
`~/libpynq-5EWC0-2023-v0.2.6/applications/<module>/` on the board and runs `make` there. The
programs look for the LCD font in `../../fonts/`, which is why they live in `applications/`.
Then on the board:

```sh
cd ~/libpynq-5EWC0-2023-v0.2.6/applications/crying
./main
```

Stop with Ctrl+C. Never copy a program built on the laptop to the board: it is for another
processor and fails with `Exec format error`.

**Check:** the program prints its status lines and the LCD shows its screen.

## 7. Start at power-on (for the demos)

Edit `/home/student/startup.sh` on the board and uncomment the line that runs a program, with
the path to your module's `main`. Details: [docs/pynq/board-facts.md](docs/pynq/board-facts.md),
"Run on boot".

At boot the program does not start in its own folder, so a relative font path such as
`../../fonts/` is not found and the display stays off. Use the absolute path
`/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT` (the crying module also takes it
from `RYB_FONT=...`). `killall main` over ssh stops it.

## 8. When something does not work

[docs/pynq/when-it-does-not-work.md](docs/pynq/when-it-does-not-work.md), then the course
the course debugging guide, then the teaching
assistants.
