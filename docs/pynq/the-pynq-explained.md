# 2 The PYNQ: how our C reaches the hardware

> Copied from team 32's code guide (chapter 2) on 5 December 2026. How libpynq reaches the hardware, the same on every board. Where it talks about frames, Bus 4/5/6 or `common/`, that is team 32's protocol: ours is in submodules/communication/README.md.

This chapter follows one byte from a line of C, `uart_send(UART0, 0xA5)`, to a voltage on a
backbone wire. Then it does the same for the ADC, the PWM, the GPIO pins and the display.

Everything said here about libpynq comes from its source code. The same version is on every
board, in `~/libpynq-5EWC0-2023-v0.2.6/library/`. The files are short and worth opening.
[Chapter 3](3-build-and-run.md) shows how a program is built and started,
[chapter 4](4-the-protocol.md) what the bytes mean, and [chapter 5](5-the-shared-code.md) how
`common/` uses the functions described here.

## 2.1 The board: two halves in one chip

The PYNQ-Z2 is built around one chip, the Xilinx **Zynq-7020**. The chip has two halves.

```text
 +--------------------------- Zynq-7020 chip ---------------------------+
 |                                                                      |
 |  processing system (PS)             programmable logic (PL)          |
 |  +----------------------------+     +-----------------------------+  |
 |  | 2 x ARM Cortex-A9, 650 MHz | AXI | FPGA fabric, set at boot by |  |
 |  | runs Linux and our         |<===>| the bitstream: UARTs, PWM,  |  |
 |  | programs                   | bus | ADC, GPIO, SPI, ...         |  |
 |  +----------------------------+     |             |               |  |
 |                                     |         switchbox           |  |
 |                                     +-------------|---------------+  |
 +---------------------------------------------------|------------------+
        |                  |                         |
   512 MB of RAM      SD card                64 pins: Arduino and
                                             Raspberry Pi headers,
                                             buttons, switches, LEDs
```

The SD card holds Linux, libpynq, our programs and the bitstream.

- The **processing system** is an ordinary small computer: two ARM Cortex-A9 cores at 650 MHz
  and 512 MB of RAM (493 MB usable), running Linux from the SD card. It is a 32-bit machine.
  Our programs run here, the same way a program runs on a laptop.
- The **programmable logic** is an **FPGA** (field-programmable gate array): a large grid of
  small logic blocks and wires whose connections are not fixed in the factory. A configuration
  file, the **bitstream**, sets those connections and so turns the grid into circuits.

The Arduino header, the Raspberry Pi header, the buttons, the switches and the LEDs are all wired
to the programmable logic, not to the ARM cores. So every contact our code has with the outside
world goes through a circuit in the fabric. The two halves talk over **AXI**, a bus inside the
chip.

| What | On our boards |
| --- | --- |
| SD card image | 5EWC0-2023-v0.2.0, the TU/e course image (Linux, Ubuntu 22.04 based) |
| libpynq | 5EWC0-2023-v0.2.6, in `~/libpynq-5EWC0-2023-v0.2.6` |
| bitstream | `/boot/io0.2.0.bit`, version 0.2.0 |
| network | the board is 10.43.0.1, user `student`, password `<board-password>` |

## 2.2 The bitstream and what is in it

At every boot, the script `/boot/boot.py` loads `/boot/io0.2.0.bit` into the fabric. The course
made this bitstream and we never change it. It contains a fixed set of **IP blocks**: ready-made
circuit designs, most of them from Xilinx, each doing one job. libpynq lists their addresses in
`~/libpynq-5EWC0-2023-v0.2.6/platform/platform.h` (section 2.3 explains what an address is):

| Block | Name in `platform.h` | Address | What it does | Used by `common/` |
| --- | --- | --- | --- | --- |
| 2 UARTs (AXI UART Lite) | `axi_uartlite_0`, `axi_uartlite_1` | 0x42C00000, 0x42C10000 | serial ports | yes, the backbone |
| switchbox | `io_switch_0` | 0x42000000 | connects blocks to pins | yes |
| GPIO | `axi_gpio_0` | 0x41200000 | 64 pins read or set by software | reset by `pynq_init` |
| interrupt controller | `axi_intc_0` | 0x43C80000 | interrupts from GPIO pins | reset by `pynq_init` |
| XADC | `xadc_wiz_0` | 0x43C10000 | the ADC for A0 to A5 | no |
| 6 PWM generators | `axi_pwm_base` + n x 0x10000 | 0x43C20000 to 0x43C70000 | square waves | no |
| 2 SPI | `axi_quad_spi_0`, `axi_quad_spi_1` | 0x41E00000, 0x41E10000 | SPI1 drives the display | yes, through the display |
| 2 IIC (I2C) | `axi_iic_0`, `axi_iic_1` | 0x41600000, 0x41610000 | I2C buses | no |
| 2 timers | `axi_timer_0`, `axi_timer_1` | 0x42800000, 0x42810000 | counters; libpynq has no functions for them | no |
| version register | `axi_version_0` | 0x40000000 | the bitstream's version number | checked by `pynq_init` |

The bitstream also holds an audio codec controller. The board's `/boot/io0.2.0.hwh`, a
description file of the bitstream, lists every block with its settings; the list above was
checked against it on 12 September.

What follows from a fixed bitstream:

- The hardware is fixed. libpynq cannot add a block; it only drives the blocks that are there.
- Some settings are fixed too. Both UARTs were built for 9600 baud, 8 data bits, no parity,
  1 stop bit, and no libpynq function changes that (section 2.8).
- A block the bitstream does not contain cannot be used, whatever a newer library offers.

## 2.3 Registers: numbers at fixed addresses

A block is controlled through its **registers**. A register is a 32-bit box inside the block,
and each one has a fixed **address**, a number, the same way a variable in memory has an
address. Writing a number into a register makes the block do something. Reading a register
tells you its state. The ARM reaches registers with the same instructions it uses for memory,
which is why this is called **memory-mapped I/O**.

UART0, for example, has four registers starting at 0x42C00000:

| Address | Register | Direction | What happens |
| --- | --- | --- | --- |
| 0x42C00000 | receive FIFO | read | gives the oldest byte that arrived |
| 0x42C00004 | transmit FIFO | write | queues one byte for sending |
| 0x42C00008 | status | read | its bits say: data waiting, a FIFO full or empty |
| 0x42C0000C | control | write | its bits empty the FIFOs |

A **FIFO** (first in, first out) is a small queue in hardware: bytes leave in the order they
came in. So sending a byte comes down to writing it at 0x42C00004. Everything libpynq does is
reads and writes like that one.

## 2.4 Reaching the registers from Linux: /dev/mem and mmap

In a Linux program, a pointer does not hold a real (physical) address. Every program gets its
own **virtual** addresses, which Linux translates. That protects the programs and the system
from each other: a program cannot write into memory that is not its own. So a program cannot
write to 0x42C00004 by itself.

Linux does offer a door to physical addresses: **`/dev/mem`**, a special file that stands for the
whole physical address space. Byte 0x42C00004 of that file is the UART's transmit register. A
second tool, **`mmap`** ("memory map"), asks Linux to make a piece of a file appear in the
program's memory. After that, reading or writing through a pointer into that piece reads or
writes the file, and here the file is the hardware.

libpynq does this in one function, `arm_shared_init`, in
`~/libpynq-5EWC0-2023-v0.2.6/library/arm_shared_memory_system.c`, lines 41 to 67 (shortened):

```c
  handle->file_descriptor = open("/dev/mem", O_RDWR | O_SYNC);
  ...
  long page_size = sysconf(_SC_PAGE_SIZE);

  uint32_t start_address = handle->address;
  uint32_t page_offset = start_address % page_size;
  start_address -= page_offset;
  handle->length += page_offset;

  handle->mmaped_region =
      mmap(NULL, handle->length, PROT_READ | PROT_WRITE, MAP_SHARED,
           handle->file_descriptor, start_address);
  ...
  return (void *)(((uint32_t)(handle->mmaped_region)) + page_offset);
```

Linux maps memory in **pages** of 4096 bytes, so the function starts the map at the page
boundary below the address and adds the difference back to the pointer it returns. Every block's
init function calls `arm_shared_init` once with the block's address and keeps the pointer. For
the UART, in `~/libpynq-5EWC0-2023-v0.2.6/library/uart.c`, lines 43 to 54:

```c
static arm_shared uart_handles[NUM_UARTS];
static volatile uint32_t *uart_ptrs[NUM_UARTS] = {
    NULL,
};

void uart_init(const int uart) {
  if (!(uart >= UART0 && uart < NUM_UARTS)) {
    pynq_error("invalid UART %d, must be 0..%d-1\n", uart, NUM_UARTS);
  }
  if (uart == UART0) {
    uart_ptrs[uart] =
        arm_shared_init(&(uart_handles[uart]), axi_uartlite_0, 4096);
```

`uart_ptrs[UART0]` points at 32-bit numbers, so `uart_ptrs[UART0][1]` is the second one, 4 bytes
after the start: the transmit register at 0x42C00004 (pointer steps are explained in
[chapter 1](1-c-for-this-code.md)).

**`volatile`.** Normally the compiler may skip a read when it thinks it already knows the value,
or merge two writes into one. For a register both are wrong: the status register changes by
itself, and every write to the transmit register sends a byte. `volatile` tells the compiler to
do every read and every write exactly as written.

**Permission.** Linux lets a program open `/dev/mem` only if it runs as root (with `sudo`) or
holds the **capability** `cap_sys_rawio`. A capability is one piece of root's power, attached
to one program file. Our board Makefiles attach it after every build, for example
[firmware/Makefile](../../submodules/communication/firmware/Makefile) line 26:

```make
    sudo setcap cap_sys_rawio+ep ./$@
```

[Chapter 3](3-build-and-run.md) covers the build. A program without it stops at its first
libpynq call with the message from `arm_shared_memory_system.c` lines 43 to 46:
`FAILED open memory: ..., please run with sufficient permissions (sudo).`

## 2.5 What pynq_init and pynq_destroy do

Both are in `~/libpynq-5EWC0-2023-v0.2.6/library/libpynq.c`, lines 24 to 40:

```c
void pynq_init(void) {
  gpio_init();
  gpio_reset();
  switchbox_init();
  switchbox_reset();

  // set line buffering on the output, should help with logging
  //  setlinebuf(stdout);
  //  setlinebuf(stderr);
}

void pynq_destroy(void) {
  gpio_reset();
  gpio_destroy();
  switchbox_reset();
  switchbox_destroy();
}
```

Step by step:

| Call | What it does (from `gpio.c` and `switchbox.c`) |
| --- | --- |
| `gpio_init` | checks the bitstream version, maps the GPIO block and the interrupt controller |
| `gpio_reset` | makes all 64 pins inputs, sets every output level to 0, switches off and clears all pin interrupts |
| `switchbox_init` | checks the version again, maps the switchbox |
| `switchbox_reset` | connects every pin to GPIO |

The version check reads the register at 0x40000000 and stops the program only when the major
version of libpynq and of the bitstream differ. Ours are 0.2.6 and 0.2.0, both major 0, so it
passes.

After `pynq_init` every pin is a plain GPIO input: nothing is driven. `pynq_init` does not start
the UARTs, the ADC, the PWMs or the display; each has its own init function. `pynq_destroy` resets
the GPIO and the switchbox again and unmaps them. It does not stop the UART or PWM blocks. Their
registers keep their values, but after `switchbox_reset` no pin is connected to them any more.

Our board program calls them in this order,
[main.c](../../submodules/communication/firmware/main.c) lines 105 to 118 and 138 to 141:

```c
    pynq_init();
    lcd_init();     /* before link_open: its 1.6 s start would overflow the uart fifo */
    w = wiring_of(id);
    node_init(&node, id);
    link_open(&link[0], UART0, w.rx0, w.tx0);
    node_add_link(&node, &link[0]);
    if (w.rx1 >= 0 || w.tx1 >= 0) {
        link_open(&link[1], UART1, w.rx1, w.tx1);
        node_add_link(&node, &link[1]);
    }
    if (id == NODE_ALGO) {
        node_forward(&node, SIG_BPM);
        node_forward(&node, SIG_LOUDNESS);
    }
```

```c
    for (i = 0; i < node.links; i++)
        uart_destroy(link[i].uart);
    lcd_destroy();
    pynq_destroy();
```

Three traps follow from the source.

**A program that ends without `pynq_destroy` leaves the hardware as it was.** A register keeps
its value until something writes it. A PWM keeps running on its pin, a UART pin stays routed.
Ctrl-C ends a program on the spot unless the program catches it. That is why
[stop.c](../../common/stop.c) exists: it turns Ctrl-C (and `kill`) into a flag, so the main loop
can set its outputs to a safe value and call `pynq_destroy` before it exits (lines 4 to 16):

```c
static volatile sig_atomic_t stop;

static void on_stop_signal(int sig)
{
    (void)sig;
    stop = 1;
}

void stop_on_sigint(void)
{
    signal(SIGINT, on_stop_signal);
    signal(SIGTERM, on_stop_signal);
}
```

**libpynq errors end the program without `pynq_destroy`.** Every libpynq function checks its
arguments (a wrong channel, a block that was not initialised) and on a problem calls
`pynq_error`. That prints a red `ERROR:` line and calls `abort()`
(`~/libpynq-5EWC0-2023-v0.2.6/library/log.c` line 97), so the program stops at once, with the
hardware left as it was. Starting a program as `DEBUG=1 ./main` makes libpynq also print its
`INFO:` lines, such as "Reset all pins".

**Two programs on one board share one switchbox.** When a second libpynq program starts, its
`pynq_init` connects every pin back to GPIO and makes it an input. That silently cuts the first
program's UART and display off their pins, and the second program's `pynq_destroy` does it again
when it ends. Stop the running
program, for example the one started at boot ([chapter 3](3-build-and-run.md)), before you start
another libpynq program on the same board.

## 2.6 The switchbox: any function on any pin

The bitstream has two UARTs, six PWMs, two SPIs, two IICs and more, and the fabric reaches 64
pins. The **switchbox** sits between them. For every pin it holds a number that says which
block's signal is on that pin. A program changes it at any time with
`switchbox_set_pin(pin, function)`.

The 64 pins, from `~/libpynq-5EWC0-2023-v0.2.6/library/pinmap.h`:

| Pin names (`io_t`) | Numbers | Where they are |
| --- | --- | --- |
| `IO_AR0` to `IO_AR13` | 0 to 13 | Arduino header; screw terminals AR0 to AR13 on the submodule board |
| `IO_A0` to `IO_A5` | 14 to 19 | Arduino analog pins; terminals A0 to A5 |
| `IO_SW0`, `IO_SW1` | 20, 21 | the two slide switches |
| `IO_BTN0` to `IO_BTN3` | 22 to 25 | the four push buttons |
| `IO_LD0` to `IO_LD3` | 26 to 29 | the four green LEDs |
| `IO_AR_SDA`, `IO_AR_SCL` | 30, 31 | Arduino I2C pins; terminals SDA and SCL |
| `IO_LD4B` to `IO_LD5G` | 32 to 37 | the two colour LEDs, red, green and blue each |
| 26 names `IO_RBPIxx`, xx the header pin | 38 to 63 | the Raspberry Pi header; the display is here |

The functions, from `~/libpynq-5EWC0-2023-v0.2.6/library/switchbox.h`:

| Function | Constants | Note |
| --- | --- | --- |
| GPIO | `SWB_GPIO` | what every pin is after `pynq_init` |
| UART 0 and 1 | `SWB_UART0_TX`, `SWB_UART0_RX`, `SWB_UART1_TX`, `SWB_UART1_RX` | the backbone |
| SPI 0 and 1 | `SWB_SPI0_CLK` to `SWB_SPI1_SS` | SPI1 drives the display |
| IIC 0 and 1 | `SWB_IIC0_SDA`, `SWB_IIC0_SCL`, `SWB_IIC1_SDA`, `SWB_IIC1_SCL` | |
| PWM 0 to 5 | `SWB_PWM0` to `SWB_PWM5` | all six work, see below |
| timer outputs | `SWB_TIMER_G0`, `SWB_TIMER_G1` | G2 to G7 are marked "not connected" |
| timer input capture | `SWB_TIMER_IC0` to `SWB_TIMER_IC7` | libpynq has no timer functions |

`switchbox.h` marks `SWB_PWM2` to `SWB_PWM5` "not connected". **That comment is wrong.** On 12
September each of the six PWM channels was routed to a pin on our board and read back through a
jumper, and all six worked. libpynq's own `leds.c` uses PWM2 and PWM3 for the green LEDs.

**How it works inside.** The switchbox keeps one byte per pin, four pins per 32-bit register,
16 registers for 64 pins. `switchbox_set_pin` reads the register that holds the pin, replaces
that pin's byte and writes the register back,
`~/libpynq-5EWC0-2023-v0.2.6/library/switchbox.c` lines 145 to 157:

```c
  // calculate the word and byte number for the given pin number
  numWordstoPass = pin_number / 4;
  byteNumber = pin_number % 4;

  // get the current value of the word containing the pin
  switchConfigValue = ioswitch[numWordstoPass];

  // clear the byte containing the pin type and set it to the new value
  switchConfigValue = (switchConfigValue & (~(0xFF << (byteNumber * 8)))) |
                      (io_type << (byteNumber * 8));

  // update the word in the switchbox with the new value
  ioswitch[numWordstoPass] = switchConfigValue;
```

A pin has one function at a time. Before routing a pin to something other than GPIO, the
function also checks whether that pin is a GPIO output; if it is, it prints a warning and makes
it an input (lines 135 to 143). `switchbox_reset` writes 0, which is `SWB_GPIO`, into all 16
registers.

**Our use.** `link_open` in [link_uart.c](../../common/link_uart.c), lines 11 to 29, routes the
pins a board needs and starts its UART:

```c
#ifndef CRY_PIN
#define CRY_PIN IO_AR1
#endif
static const io_t net_pin[NET_COUNT] = {IO_AR0, CRY_PIN, IO_AR2};

int link_open(struct link *l, int uart, int rx_net, int tx_net)
{
    l->uart = uart;
    l->rx_net = rx_net;
    l->tx_net = tx_net;
    l->impl = NULL;
    if (rx_net >= 0)
        switchbox_set_pin(net_pin[rx_net], uart == UART0 ? SWB_UART0_RX : SWB_UART1_RX);
    if (tx_net >= 0)
        switchbox_set_pin(net_pin[tx_net], uart == UART0 ? SWB_UART0_TX : SWB_UART1_TX);
    uart_init(uart);
    uart_reset_fifos(uart);
    return 0;
}
```

With `wiring_of` in [signals.h](../../common/signals.h) that gives this routing:

| Board | UART0 receive | UART0 transmit | UART1 receive | UART1 transmit |
| --- | --- | --- | --- | --- |
| heartbeat, node 1 | AR2 (`NET_CMD`) | AR0 (`NET_HB`) | not used | not used |
| crying, node 2 | AR2 (`NET_CMD`) | AR1 (`NET_CRY`) | not used | not used |
| decision, node 3 | AR0 (`NET_HB`) | AR2 (`NET_CMD`) | AR1 (`NET_CRY`) | not routed |
| motor, node 4 | AR2 (`NET_CMD`) | not routed | not used | not used |

Only the decision board listens to two wires, so only it uses both UART blocks.
[pins_test.c](../../submodules/communication/tests/pins_test.c) sets the decision board's
routing on a real board, reads it back with `switchbox_get_pin`, and checks that
`switchbox_reset` returns the pins to GPIO.

**The display costs no Arduino pin.** Its six pins are on the Raspberry Pi header,
`~/libpynq-5EWC0-2023-v0.2.6/platform/lcdconfig.h` lines 35 to 40:

```c
#define LCD_MOSI    IO_RBPI33 /* AR_SDA */
#define LCD_SCLK    IO_RBPI35 /* AR_SCL */
#define LCD_CS      IO_RBPI36 /* AR13 */
#define LCD_DC      IO_RBPI37 /* AR12 */
#define LCD_RESET   IO_RBPI38 /* AR11 */
#define LCD_BL      IO_RBPI40 /* AR10 */
```

The comments name Arduino pins, but the comments are wrong: the constants are Raspberry Pi pins.
Measured on 12 September, after `display_init` every Arduino pin (AR0 to AR13, SDA, SCL) still
reads back as GPIO. So all Arduino pins and A0 to A5 stay free for the submodules and the
backbone.

The separate small Arduino SPI header on the PYNQ-Z2 is not in `pinmap.h`, so the switchbox
cannot reach it.

## 2.7 From a Zynq pin to the backbone wire

Between the chip and the backbone, a signal passes through these parts:

```text
 Zynq pin (AR0 is chip pin T14)
    |
 200 ohm series resistor, on the PYNQ-Z2 itself
    |
 Arduino header of the PYNQ-Z2
    |
 TU/e protection shield: a diode per Arduino pin, buffers on A0..A5
    |
 40-way ribbon cable
    |
 submodule board: screw terminal AR0
    |
 your jumper wire
    |
 submodule board: screw terminal Bus 4 --- large connector --- backbone Bus 4
                                                                   |
                          the same path in reverse on every board listening to Bus 4
```

- **The 200 ohm resistor** sits on the PYNQ-Z2 between the FPGA and each Arduino digital pin. The
  PYNQ-Z2 manual says it is there to limit the current in an accidental short circuit.
- **The protection shield** plugs onto the PYNQ's Arduino and Raspberry Pi headers, and the
  display plugs onto the shield. The course describes a diode on each Arduino digital pin, so
  those pins stay usable as inputs and outputs, and buffer circuits on A0 to A5 that make them
  **input only**: the switchbox will route an output to A0, but with the shield on nothing comes
  out. The shield's schematic is not published.
- **The 40-way ribbon cable** joins the shield to the submodule board. It also carries power:
  without it, the PYNQ gets no power from the backbone.
- **The submodule board** has screw terminals for AR0 to AR13, A0 to A5, SDA, SCL and GND on the
  PYNQ side, and Bus 4 to Bus 20, Serial RX, Serial TX, Serial GND, Mic, HB1 to HB3, Motor A,
  Motor F and Power 1 to 3 on the backbone side. The photos in
  [docs/bench/bench-overview.jpg](../bench/bench-overview.jpg) show the labels.
- **Our jumpers**, the same on every board: AR0 to Bus 4 (`NET_HB`), AR1 to Bus 5 (`NET_CRY`),
  AR2 to Bus 6 (`NET_CMD`), GND to GND Serial; on the team's backbone, where Bus 5 is tied to
  ground, AR1 goes to Bus 7, same code (see [demo-1.md](../../integration/demo-1.md) step 1).
  Three boards talked over Bus 4, 6 and 7 on 24 September 2026, with the pins then in another
  order (AR2 on Bus 4, AR1 on Bus 7, AR0 on Bus 6).

**Voltages, measured.** A pin driven high reads about **2.4 V** at its screw terminal, not
3.3 V, even with nothing connected to it. The drop is somewhere in the stack; where exactly is
not known. The Zynq reads an input as high from **2.0 V** up (3.3 V inputs, Xilinx data sheet
DS187). So a high on the backbone has about 0.4 V to spare. That has been enough in every test
so far, but it is not much.

**Limits**, from the PYNQ-Z2 manual, for the Arduino digital pins:

| Board state | Absolute minimum | Recommended minimum | Recommended maximum | Absolute maximum |
| --- | --- | --- | --- | --- |
| powered | -0.4 V | -0.2 V | 3.4 V | 3.75 V |
| unpowered | -0.4 V | not given | not given | 0.55 V |

- The pins are **not 5 V tolerant**. Never connect a 5 V signal, or anything above 3.3 V, to any
  pin.
- An unpowered board may see at most 0.55 V on a pin. Our backbone lines rest high (section
  2.8), so a board that is switched off while the others run has a high line on its receive
  pins. What actually reaches the chip in that case, after the shield, has not been measured.

**Dead pins.** Not every pin gets through every stack. On 21 September, on one stack (shield,
ribbon and submodule board), AR3, AR7 and AR8 read 0 V at the terminals while the program drove
them high. Other stacks lost other pins or none, and AR3 worked on another stack the same day. A
different set on each stack points at bad contacts, not at the design. Before you rely on a pin, drive it high (example in
[2.12](#212-gpio-buttons-switches-and-leds)) and measure it at its screw terminal. If AR1 is
dead on a crying or decision board, the crying pin can move without changing the code
([link_uart.c](../../common/link_uart.c) lines 6 to 13): build with `make CRY_PIN=IO_AR4` in
`firmware/`, or `make -f Makefile.board CRY_PIN=IO_AR4` in `tests/`, and move that board's
jumper to match.

## 2.8 The UART

A **UART** (universal asynchronous receiver-transmitter) sends bytes one bit at a time over one
wire. "Asynchronous" means there is no clock wire: both ends agree on the speed beforehand, and
the receiver times the bits itself, starting from the start bit.

The line rests high. A byte is a low **start bit**, the 8 data bits with the lowest bit first,
and a high **stop bit**: 10 bits. The frame sync byte 0xA5 (binary 1010 0101) looks like this:

```text
        idle  start b0    b1    b2    b3    b4    b5    b6    b7    stop  idle
        1     0     1     0     1     0     0     1     0     1     1     1
 high   ------+     +-----+     +-----+           +-----+     +-----------------
              |     |     |     |     |           |     |     |
 low          +-----+     +-----+     +-----------+     +-----+
              <---------------------- 10 bits, 1.04 ms ---------------------->
```

**Speed.** **Baud** is bits per second. At 9600 baud a bit takes 104 us and a byte 1.04 ms. Both
our UARTs are fixed at **9600 baud, 8 data bits, no parity, 1 stop bit (8N1)**: the bitstream
was built with that speed, and no libpynq function takes a speed.
[uart_timing_test.c](../../submodules/communication/tests/uart_timing_test.c) sends 2000 bytes
and times them from software. That count reads a little above 9600, and the difference is not
the UART: the clock stops when the last byte goes into the FIFO, while about 16 bytes are still
waiting to go out. The real bit period is to be measured with the logic analyser (bench test
T4).

**The block.** Each UART is a Xilinx **AXI UART Lite** (Xilinx document PG142), with a
**16-byte receive FIFO** and a **16-byte transmit FIFO**. libpynq names its four registers and
their bits in `~/libpynq-5EWC0-2023-v0.2.6/library/uart.c`, lines 28 to 41:

```c
#define UART_REG_RECEIVE_FIFO 0
#define UART_REG_TRANSMIT_FIFO 1
#define UART_REG_STATUS 2
#define UART_REG_CONTROL 3

#define UART_REG_STATUS_BIT_RX_FIFO_HAS_DATA 1
#define UART_REG_STATUS_BIT_RX_FIFO_FULL 2
#define UART_REG_STATUS_BIT_TX_FIFO_EMPTY 4
#define UART_REG_STATUS_BIT_TX_FIFO_FULL 8

#define UART_REG_CONTROL_BIT_CLEAR_TX_FIFO 1
#define UART_REG_CONTROL_BIT_CLEAR_RX_FIFO 2
#define UART_REG_CONTROL_BIT_CLEAR_FIFOS                                       \
  (UART_REG_CONTROL_BIT_CLEAR_RX_FIFO | UART_REG_CONTROL_BIT_CLEAR_TX_FIFO)
```

The register numbers are positions in `uart_ptrs[uart]`, 4 bytes apart (section 2.3). The bit
values 1, 2, 4 and 8 are bits 0 to 3 of the status register;
[chapter 1](1-c-for-this-code.md#12-hexadecimal-and-bits) explains how `&` picks out a bit.

**The functions**, exactly as the source behaves:

| Function | What it does |
| --- | --- |
| `uart_init(uart)` | maps the UART's registers. Does not empty the FIFOs and sets no speed. |
| `uart_reset_fifos(uart)` | writes 3 into the control register: empties both FIFOs. Bytes in them are lost. |
| `uart_send(uart, byte)` | **waits while the transmit FIFO is full**, then writes the byte into it. Returns when the byte is in the FIFO, not when it has left the wire. |
| `uart_has_data(uart)` | true when the receive FIFO holds at least one byte. Never waits. |
| `uart_recv(uart)` | **waits until the receive FIFO has a byte**, then returns it. If no byte ever comes, it never returns. |
| `uart_has_space(uart)` | true when the transmit FIFO is not full. |
| `uart_destroy(uart)` | unmaps the registers. The UART block itself keeps running. |

Every one of them checks the UART number, all but `uart_init` also check that `uart_init` was
called, and on a problem they abort the program (section 2.5). Here is `uart_send`, `uart.c`
lines 72 to 83:

```c
void uart_send(const int uart, const uint8_t data) {
  if (!(uart >= UART0 && uart < NUM_UARTS)) {
    pynq_error("invalid UART %d, must be 0..%d-1\n", uart, NUM_UARTS);
  }
  if (uart_ptrs[uart] == NULL) {
    pynq_error("UART%d has not been initialized.\n", uart);
  }
  while ((uart_ptrs[uart][UART_REG_STATUS] &
          UART_REG_STATUS_BIT_TX_FIFO_FULL) == UART_REG_STATUS_BIT_TX_FIFO_FULL)
    ;
  uart_ptrs[uart][UART_REG_TRANSMIT_FIFO] = data;
}
```

So yes, `uart_send` blocks when the transmit FIFO is full, and it waits by **spinning**: the
empty `while` loop reads the status register again and again, as fast as the core can, without
sleeping. Into an empty FIFO, about 16 bytes go in at once; each further byte waits about
1.04 ms for room. `uart_recv` spins the same way on the "has data" bit.

`uart.h` describes `uart_init` as setting up "a buffer size of 4096 bytes". That 4096 is the size
of the register window that is mapped, one page. There is no 4096-byte buffer anywhere: the only
buffers are the two 16-byte FIFOs.

**How `common/` uses them.** [link_uart.c](../../common/link_uart.c), lines 31 to 47:

```c
int link_send(struct link *l, const uint8_t *buf, int n)
{
    int i;

    for (i = 0; i < n; i++)
        uart_send(l->uart, buf[i]);
    return n;
}

int link_recv(struct link *l, uint8_t *buf, int max)
{
    int i = 0;

    while (i < max && uart_has_data(l->uart))
        buf[i++] = uart_recv(l->uart);
    return i;
}
```

Neither ever waits in practice. `link_send` gets one frame, at most 14 bytes, every 100 ms. The
previous frame needed 14.6 ms to leave, so the transmit FIFO is empty again and all 14 bytes fit.
`link_recv` calls `uart_recv` only after `uart_has_data` has said a byte is there.

**Why the 16-byte receive FIFO matters.** There is no Linux driver, no interrupt and no software
buffer behind these UARTs. A byte that arrives waits in the receive FIFO until our program reads
it, and nowhere else. When 16 bytes are waiting, the next byte is lost. The UART does record this
in an overrun bit of its status register (bit 5, per PG142), but libpynq never reads that bit, so
the program is not told. The frame that lost a byte then fails its CRC check. One frame is at
most 14 bytes and arrives once per 100 ms per wire, which leaves a program about 85 ms to empty
the FIFO. [Chapter 4](4-the-protocol.md#411-one-timing-rule-for-every-program) turns that into
the timing rule for every main loop.

## 2.9 One byte, from C to Bus 4

The heartbeat board sends the first byte of a frame. What happens, in order:

1. `node_tick` decides it is time to send, builds the frame and hands it to `link_send`
   ([chapter 5](5-the-shared-code.md)), which calls `uart_send(UART0, 0xA5)` for its first byte.
2. `uart_send` reads the status register (0x42C00008) through its mapped pointer until bit 3,
   "transmit FIFO full", is 0.
3. It writes 0xA5 through the pointer. The ARM turns that into a write on the AXI bus to the
   physical address 0x42C00004.
4. `axi_uartlite_0` puts 0xA5 in its transmit FIFO. `uart_send` returns and the program goes on.
5. The UART's transmitter takes the byte from the FIFO and shifts out its 10 bits, 104 us each.
6. The switchbox connects UART0's transmit output to pin AR0. `link_open` set that up when the
   program started: `wiring_of(NODE_HB)` gives `tx0 = NET_HB`, and `net_pin[NET_HB]` is `IO_AR0`.
7. The Zynq pin switches between 3.3 V and 0 V. The signal passes the 200 ohm resistor, the
   shield, the ribbon and the AR0 terminal (a high reads about 2.4 V there), the jumper to Bus 4,
   and the backbone.
8. On the decision board the path runs backwards: Bus 4, jumper, AR0 terminal, ribbon, shield,
   Zynq pin, switchbox, the receive input of its UART0. That UART samples the bits, rebuilds
   0xA5, puts it in its receive FIFO and sets status bit 0, "has data".
9. The decision board's next `node_tick` calls `link_recv`. `uart_has_data` sees bit 0,
   `uart_recv` reads the receive register (0x42C00000 on that board) and gets 0xA5. The frame
   decoder takes it as the start of a frame.

From step 3 to step 8 takes about 1 ms. Step 9 happens at the decision board's next
`node_tick`, which should be within 10 ms.

## 2.10 The ADC

An **ADC** (analog-to-digital converter) turns a voltage into a number. The Zynq has one built
in, the **XADC**, a 12-bit converter (Xilinx document UG480). The bitstream connects it to the
pins A0 to A5. No code in `common/` uses it; a submodule program that needs it calls these
functions itself.

**The path.** A0 terminal, shield, a voltage divider on the PYNQ-Z2, the XADC. The divider
scales 0 to 3.3 V on the pin down to the 0 to 1 V that the XADC measures. Measured on 23
September: a circuit connected to the A0 terminal sees about **3.3 kohm to ground**. Whatever
the shield's buffers do, do not count on A0 being a high-resistance input. Keep A0 to A5 between
0 and 3.3 V.

**The functions**, in `~/libpynq-5EWC0-2023-v0.2.6/library/adc.c`:

| Function | What it does |
| --- | --- |
| `adc_init()` | maps the XADC's registers. `pynq_init` does not do this. |
| `adc_read_channel_raw(ADCn)` | returns the XADC's register as a number from 0 to 65535 |
| `adc_read_channel(ADCn)` | returns the same reading times 3.23 / 65536, as a `double` in volts |
| `adc_destroy()` | unmaps the registers |

The XADC keeps its 12-bit result in the top 12 bits of a 16-bit register, which is why the full
range is 0 to 65535 and why libpynq divides by 65536. `adc_read_channel`, lines 87 to 95:

```c
double adc_read_channel(const adc_channel_t channel) {
  (void)check_channel_adc(channel);
  (void)check_initialized_adc();

  // TODO we need to calibrate this
  double value = adc[channel] * (3.23 / twopow16);

  return value;
}
```

The 3.23 V full scale carries a "TODO we need to calibrate this". The PYNQ-Z2's divider implies
a full scale of about 3.32 V, so `adc_read_channel` may read about 2.7 % low. The raw count for a
known voltage has not been measured on our boards yet. If the absolute voltage matters to you,
put a known voltage on the pin, read `adc_read_channel_raw`, and compare.

**Channel names are not pin numbers.** `ADC0` to `ADC5` are not 0 to 5, and they are not
`IO_A0` to `IO_A5` either. They are positions of the XADC's result registers,
`~/libpynq-5EWC0-2023-v0.2.6/library/adc.h` lines 43 to 56:

```c
typedef enum {
  /** ADC channel for pin IO_A0 */
  ADC0 = ((0x240 / 4) + 1),
  /** ADC channel for pin IO_A1 */
  ADC1 = ((0x240 / 4) + 9),
  /** ADC channel for pin IO_A2 */
  ADC2 = ((0x240 / 4) + 6),
  /** ADC channel for pin IO_A3 */
  ADC3 = ((0x240 / 4) + 15),
  /** ADC channel for pin IO_A4 */
  ADC4 = ((0x240 / 4) + 5),
  /** ADC channel for pin IO_A5 */
  ADC5 = ((0x240 / 4) + 13),
} adc_channel_t;
```

Pass `ADC0` to the ADC functions and `IO_A0` to the switchbox and GPIO functions. Any other
number stops the program with "Invalid ADC channel".

**Timing.** `adc_read_channel_raw` does not start a conversion. The XADC converts on its own,
all the time, and the register always holds its newest result. Measured on 12 September: a
program can read the register about 2.4 million times per second, but a new conversion arrives
only about 135 000 times per second (a lower bound). Reading faster returns the same value again.

A short example (not in the repo; it compiles against libpynq 0.2.6):

```c
uint32_t raw;
double volts;

adc_init();
raw = adc_read_channel_raw(ADC0);      /* pin A0, 0 to 65535 */
volts = adc_read_channel(ADC0);        /* the same reading times 3.23 / 65536 */
printf("A0 raw %u, %.3f V\n", (unsigned)raw, volts);
adc_destroy();
```

## 2.11 PWM

**PWM** (pulse-width modulation) is a square wave with a fixed **period** whose high part, the
**duty cycle**, you choose. The course asks the motor board for two PWM signals at 1 kHz (Main
Document, section 2.4). No code in `common/` uses PWM.

The bitstream has six PWM generators, PWM0 to PWM5. Each has its own register page, 0x10000
apart, starting at 0x43C20000. Its registers, from `pwm.c`: DUTY (0), PERIOD (1), NEW_STEP_COUNT
(2) and CUR_STEP_COUNT (3).

**Units.** Period and duty are counted in **clock cycles of the 100 MHz fabric clock, 10 ns
each**. `pwm.h` does not say so, but libpynq's own notes in
`~/libpynq-5EWC0-2023-v0.2.6/applications/scpi-bridge/commands.txt` (lines 23 and 24) do, and on
13 September a PWM set to 1 kHz on our board measured exactly 1.0000 ms per period with a
hardware timer. So:

```text
 period = 100 000 000 / frequency in Hz          1 kHz  ->  period = 100 000
 duty   = period x the fraction of time high     50 %   ->  duty   =  50 000
```

**The functions**, in `~/libpynq-5EWC0-2023-v0.2.6/library/pwm.c`:

| Function | What it does |
| --- | --- |
| `pwm_init(ch, period)` | maps channel `ch`, sets its duty to 0, its period to `period`, and its step count to -1, which means "run continuously" |
| `pwm_set_duty_cycle(ch, duty)` | the output is high for `duty` clock cycles of every period |
| `pwm_set_period(ch, period)` | changes the period |
| `pwm_get_duty_cycle(ch)`, `pwm_get_period(ch)` | read the values back |
| `pwm_destroy(ch)` | unmaps the channel; the generator keeps running |

`pwm_init`, lines 61 to 70:

```c
void pwm_init(const int pwm, const uint32_t period) {
  if (pwm < 0 || pwm >= NUM_PWMS) {
    pynq_error("pwm_init: invalid pwm=%d, must be 0..%d-1\n", pwm, NUM_PWMS);
  }
  uint32_t channelAddr = axi_pwm_base + (pwm * 0x10000);
  initializedChannel[pwm] = arm_shared_init(&channels[pwm], channelAddr, 512);
  initializedChannel[pwm][PWM_REG_DUTY] = 0;
  initializedChannel[pwm][PWM_REG_PERIOD] = period;
  initializedChannel[pwm][PWM_REG_NEW_STEP_COUNT] = -1;
}
```

The -1 in the step count matters: measured on our board, without it the generator does not run.
That the output is high during the duty part follows from libpynq's LED code, which uses duty
255 of period 256 for full brightness.

An example that needs no wiring: 1 kHz at 50 % on green LED 0, which then glows at about half
brightness (not in the repo; it compiles against libpynq 0.2.6):

```c
switchbox_set_pin(IO_LD0, SWB_PWM0);   /* green LED 0 */
pwm_init(PWM0, 100000);                /* 100 000 cycles of 10 ns = 1 ms: 1 kHz */
pwm_set_duty_cycle(PWM0, 50000);       /* high for half of it: 50 % */
```

Traps:

- `pwm_init` does not connect a pin. Without `switchbox_set_pin(pin, SWB_PWMn)` nothing comes
  out.
- Never route a PWM to A0 to A5: with the shield on they are inputs only. Use an AR pin that you
  have measured (section 2.7).
- `pwm_init` sets the duty back to 0. Call it once at the start, not in the loop.
- What the generator does when the duty is larger than the period is not known. Do not do it.
- A PWM keeps running when the program ends without `pynq_destroy` (section 2.5). After
  `pynq_destroy` its pin is a GPIO input again, but the generator itself keeps running until the
  next `pwm_init` or a reboot.
- `green_leds_init_pwm` and `color_leds_init_pwm` in `leds.c` call `pwm_init` on PWM0 to PWM3
  and PWM0 to PWM2, and route them to the LEDs. Do not use them on a board that uses those PWM
  channels for anything else.

## 2.12 GPIO, buttons, switches and LEDs

**GPIO** (general-purpose input/output) is a pin that the program reads or sets directly, high
or low. After `pynq_init` every pin is a GPIO input.

The GPIO block has two halves of 32 pins. `gpio.c` uses four registers: register 0 holds the
levels of pins 0 to 31, register 1 their directions (a 1 bit means input), and registers 2 and 3
do the same for pins 32 to 63. Each function below changes or reads one bit.

| Function | What it does |
| --- | --- |
| `gpio_set_direction(pin, dir)` | `GPIO_DIR_INPUT` or `GPIO_DIR_OUTPUT` |
| `gpio_set_level(pin, level)` | `GPIO_LEVEL_HIGH` or `GPIO_LEVEL_LOW` |
| `gpio_get_level(pin)` | returns `GPIO_LEVEL_HIGH` or `GPIO_LEVEL_LOW` |
| `gpio_reset_pin(pin)` | makes the pin an input with level low |

The pin is an `io_t`, for example `IO_AR3`. Measured on our board (12 September), a program can
switch a pin every 0.60 us, but that is software timing: Linux can pause a program at any
moment.

The examples in this section are not in the repo; each compiles against libpynq 0.2.6. This one
holds AR3 high for 10 seconds, long enough to measure its terminal:

```c
gpio_set_direction(IO_AR3, GPIO_DIR_OUTPUT);
gpio_set_level(IO_AR3, GPIO_LEVEL_HIGH);
sleep_msec(10000);                          /* 10 s to put the meter on the terminal */
gpio_set_level(IO_AR3, GPIO_LEVEL_LOW);
```

And reading a pin:

```c
gpio_set_direction(IO_AR8, GPIO_DIR_INPUT);
if (gpio_get_level(IO_AR8) == GPIO_LEVEL_HIGH)
    printf("AR8 is high\n");
```

**Buttons and switches** (`buttons.c`) are GPIO inputs with their own numbers: `BUTTON0` to
`BUTTON3` are 0 to 3 and `SWITCH0`, `SWITCH1` are 0 and 1, not the `IO_BTN0` or `IO_SW0` pin
numbers.

```c
buttons_init();
switches_init();
if (get_button_state(BUTTON0) == BUTTON_PUSHED)
    printf("BTN0 pushed\n");
if (get_switch_state(SWITCH0) == SWITCH_ON)
    printf("SW0 reads on\n");
```

`get_switch_state` returns `SWITCH_ON` when the pin reads low (`buttons.c` line 225). Which
physical position of the switch that is, we have not checked; try it before you rely on it.
The `wait_until_...` functions in `buttons.h` spin until a button changes, like `uart_recv`, so
they stop everything else in the program, including the backbone.

**LEDs** (`leds.c`): `leds_init_onoff()` once, then `green_led_on(n)` and `green_led_off(n)`
for the green LEDs 0 to 3, and `color_led_on()`, `color_led_off()` or
`color_led_onoff(red, green, blue)` for colour LED 0. The PWM versions for dimming take PWM
channels (section 2.11).

```c
leds_init_onoff();
green_led_on(0);      /* LD0 on */
green_led_off(0);     /* and off again */
```

libpynq also has functions for interrupts on GPIO pins (`interrupt.h`). Our code does not use
them.

## 2.13 The display

The display is a 240 x 240 colour TFT panel with an ST7789 controller chip. It plugs onto the
shield's Raspberry Pi header and is driven over **SPI** (serial peripheral interface): a clock
wire, a data wire and a chip-select wire, and the sender puts out one data bit per clock tick.
This display adds a data/command wire (**DC**): low means the byte is a command for the
controller, high means it is data. The bitstream's second SPI block, `axi_quad_spi_1`, drives
it.

| Signal | Pin | Driven by |
| --- | --- | --- |
| data (MOSI) | RBPI33 | SPI1 |
| clock (SCLK) | RBPI35 | SPI1 |
| chip select (CS) | RBPI36 | SPI1 |
| data/command (DC) | RBPI37 | GPIO |
| reset | RBPI38 | GPIO |
| backlight (BL) | RBPI40 | GPIO |

**`display_init(&display)`** routes these six pins, resets the panel, sends the controller its
set-up commands and switches the backlight on. Its `sleep_msec` calls in `display.c` add up to
about 1.6 s, so call it once at the start. `display_destroy` unmaps the SPI block; it does not
clear the screen or switch off the backlight.

**Text needs a font file.** `InitFontx` only stores the file name; the file is opened when the
first character is drawn. If the file is not there, that first character prints
`Fontx:... not found.` and the program aborts. A program started at boot does not run in your
folder, so the path must be absolute, [lcd.c](../../common/lcd.c) lines 5 to 9:

```c
/* ILGH16XB is 8 by 16 pixels, 12 rows of 18 pixels and 28 columns fit in 240.
 * The path must be absolute or the font is not found when started at boot. */
#define ROW_H 18
#define CHAR_W 8
#define FONT_PATH "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT"
```

**Why drawing is slow.** libpynq draws a character pixel by pixel. For every lit pixel of the
character, `displayDrawPixel` sends three commands and ten data bytes,
`~/libpynq-5EWC0-2023-v0.2.6/library/display.c` lines 328 to 333:

```c
  spi_master_write_command(display, 0x2A); // set column(x) address
  spi_master_write_addr(display, _x, _x);
  spi_master_write_command(display, 0x2B); // set Page(y) address
  spi_master_write_addr(display, _y, _y);
  spi_master_write_command(display, 0x2C); // memory write
  spi_master_write_data_word(display, color);
```

and every command waits until the SPI block has sent everything, then sleeps, lines 65 to 72:

```c
bool spi_master_write_command(display_t *display, uint8_t cmd) {
  gpio_set_level(display->_dc, spi_to_gpio(SPI_Command_Mode));
  spi0[0x68 / 4] = cmd;
  while (((spi0[0x64 / 4]) & 4) == 0) {
  }
  usleep(1);
  return true;
}
```

A printable character of the 8 x 16 font has between 2 and 42 lit pixels, 21 on average
(counted in the font file), so one character can mean over a hundred commands, each followed by
a sleep. On top of that, `lcd.c` first clears the character's cell, and libpynq reads the
character's shape from the font file for every character it draws.

**What it costs.** [lcd.c](../../common/lcd.c) uses the screen as 12 rows of 28 characters,
keeps a copy of what is shown, and redraws only the characters that changed. So the cost is per
changed character: a row that did not change costs almost nothing, and each changed character
costs roughly 5 to 6 ms. That figure is derived from the
[display_test.c](../../submodules/communication/tests/display_test.c) run of 12 September, in
which a row with about one changed digit per call averaged 6.87 ms; it still has to be
measured directly. A row where most of its 28 characters change can take around 100 ms. While
the display draws, nothing reads the UART, and the receive FIFO only covers about 85 ms, so a
program must change only a few characters per pass and build a new screen over several passes.
The Demo 1 program draws one row per pass,
[main.c](../../submodules/communication/firmware/main.c) lines 14 to 20:

```c
/* one display row per pass: a changed character costs about 5 to 6 ms and a
 * fully changed row about 100 ms, more than the 85 ms the uart fifo covers.
 * 11 rows at 20 ms is a full screen every 220 ms. */
#define ROW_MS 20

/* the rows: the board, one row per signal (row = signal id), boards, counters */
enum { ROW_TITLE = 0, ROW_BOARDS = SIG_COUNT, ROW_COUNTS, ROW_ERRORS, ROWS };
```

Colours are 16-bit numbers (5 bits red, 6 green, 5 blue). `display.h` names a few, such as
`RGB_BLACK` and `RGB_WHITE`, and `rgb_conv(r, g, b)` makes others.
[Chapter 5](5-the-shared-code.md) goes through `lcd.c` line by line.

## 2.14 Handling the hardware

- **Lift the shield and the display by the head and the back, never by the sides.** Lifting by
  the sides bends the Raspberry Pi header pins. The display lives on those pins (RBPI33 to
  RBPI40) and there is no second set, so a bent pin means a dead display.
- **Give the board proper power.** Boards powered from a weak USB port (a laptop, a hub) froze
  and reset by themselves. Use a proper USB charger, or power the board from the backbone's
  12 V: set the jumpers S7 and S8 on the submodule board, move the PYNQ's power jumper from USB
  to REG, and keep the ribbon cable connected.
- **Do not press PROG.** The PROG button next to the four push buttons clears the programmable
  logic, and with it every block of section 2.2. Pressing it while a program runs froze the
  board.
- **Never plug the PYNQ into a TU/e network socket.** The board runs its own DHCP server (the
  service that hands out network addresses, which is why a laptop connects to it without any
  set-up). The course warns that this disables the socket.
- **Shut down before switching off**: `sudo halt`, then the power switch. Switching off a
  running board can corrupt the SD card
  ([PYNQ setup guide](../course/PYNQ%20setup%20guide%20v1.0.pdf), step 5).
- **Nothing above 3.3 V on any pin**, no 5 V logic, and A0 to A5 are inputs only (section 2.7).
- **Measure a pin at its terminal before you rely on it** (sections 2.7 and 2.12).

## 2.15 libpynq functions our code uses

Found by searching `common/` and `submodules/communication/` for every libpynq function. Files
that only mention a function in a comment are left out.

| Function | Header | What it does | Called in |
| --- | --- | --- | --- |
| `pynq_init` | `libpynq.h` | maps GPIO and switchbox, all pins to GPIO inputs (2.5) | `firmware/main.c`; tests `pins_test`, `uart_timing_test`, `loopback_test`, `display_test`, `link_test` |
| `pynq_destroy` | `libpynq.h` | resets GPIO and switchbox, unmaps them (2.5) | `firmware/main.c`; the same five tests |
| `switchbox_set_pin` | `switchbox.h` | connects a pin to a block (2.6) | `common/link_uart.c`; tests `pins_test`, `uart_timing_test` |
| `switchbox_get_pin` | `switchbox.h` | reads which block a pin is connected to | test `pins_test` |
| `switchbox_reset` | `switchbox.h` | connects every pin to GPIO | test `pins_test` |
| `uart_init` | `uart.h` | maps a UART's registers (2.8) | `common/link_uart.c`; tests `pins_test`, `uart_timing_test` |
| `uart_reset_fifos` | `uart.h` | empties both FIFOs | `common/link_uart.c`; tests `pins_test`, `uart_timing_test` |
| `uart_send` | `uart.h` | waits for room, puts one byte in the transmit FIFO | `common/link_uart.c`; test `uart_timing_test` |
| `uart_has_data` | `uart.h` | is a byte waiting in the receive FIFO? | `common/link_uart.c`; test `pins_test` |
| `uart_recv` | `uart.h` | waits for a byte, returns it | `common/link_uart.c` |
| `uart_has_space` | `uart.h` | is there room in the transmit FIFO? | test `pins_test` |
| `uart_destroy` | `uart.h` | unmaps a UART's registers | `firmware/main.c`; tests `pins_test`, `uart_timing_test`, `loopback_test`, `link_test` |
| `display_init` | `display.h` | routes the display pins, sets up the panel (2.13) | `common/lcd.c` |
| `displayFillScreen` | `display.h` | paints the whole screen one colour | `common/lcd.c` |
| `displayDrawFillRect` | `display.h` | paints a rectangle | `common/lcd.c` |
| `displayDrawString` | `display.h` | draws text, pixel by pixel | `common/lcd.c` |
| `display_destroy` | `display.h` | unmaps the SPI block | `common/lcd.c` |
| `InitFontx` | `fontx.h` | stores the font file names | `common/lcd.c` |
| `sleep_msec` | `util.h` | sleeps a number of milliseconds (`usleep` inside) | `firmware/main.c` |

`common/` also uses these libpynq types and constants: `io_t`, `IO_AR0`, `IO_AR1`, `IO_AR2`,
`SWB_UART0_TX`, `SWB_UART0_RX`, `SWB_UART1_TX`, `SWB_UART1_RX`, `UART0`, `UART1`, `display_t`,
`FontxFile`, `RGB_BLACK` and `RGB_WHITE`. The tests add `io_configuration_t` and `SWB_GPIO`.

The ADC, PWM, GPIO, button and LED functions of sections 2.10 to 2.12 appear nowhere in
`common/`. A submodule program that needs them calls them itself.
