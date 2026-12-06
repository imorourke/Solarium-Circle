# Solarium Circle

Jib computer implemented in the Circle STD library for bare-metal Raspberry Pi computation.

## Requirements

* Rust and `cargo` installed, with the `armv6-none-eabihf` library. This will likely require nightly.
* A `gcc`/`g++` `armv6-none-eabihf` compiler and supporting libraries. On Linux this is usually provided in standard repository repos.
* `cbindgen` installed and on `$PATH`

## Compiling

To run, make the `circle-stdlib` components within `lib/circle-stdlib` using the included readme. Then, enter the `src` dir and run `make`.

Copy both the firmware files by `circle-stdlib` to a FAT32 SD card partition, and then create a `cbos` directory and place the `bootloader.bin` and `cbos.img` raw OS image file. These may be obtained from the [Solarium Releases](https://github.com/imorourke/Solarium/releases/latest/). Note that the OS image from the Releases will have to be converted into a raw image with `cbos-util to-raw hd.cbfs cbfs.img`, also provided within the rreleases page.

## Running

Once installed, put the SD card into a Raspberry Pi and power on. Within ~10 seconds CB/OS should boot up and allow for USB text I/O with an HDMI monitor.

## Testing and Debugging

There is also a test program which runs on a desktop computer, allowing for debugging of the `jiblink` interface between C/C++ and Rust. This is located in the `test` folder. To run, enter the `test` directory and run `make`.
