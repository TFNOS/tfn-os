// The ROM bootloader steps over esptool-js: read the chip, the flash and the MAC, read the partition table, save a
// copy of the flash, write the files and start the board again. The test mode uses FakeEsp (fake.js) in its place.
import { ESPLoader, Transport } from '../../vendor/esptool-js-0.7.0/bundle.js';
import { flashMBFromText } from './core.js';
import { md5Hex } from './md5.js';

const BAUD = 460800;
const RESET_MS = 100;
// The RTC watchdog of the ESP32-S3 (the values of esptool, targets/esp32s3.py watchdog_reset): esptool-js 0.7.0 has
// no watchdog reset for this chip
const S3_RTC_CNTL = 0x60008000;
const S3_WDT_CONFIG0 = S3_RTC_CNTL + 0x98;
const S3_WDT_CONFIG1 = S3_RTC_CNTL + 0x9c;
const S3_WDT_PROTECT = S3_RTC_CNTL + 0xb0;
const S3_WDT_KEY = 0x50d83aa1;
// enable, the stage 0 action = a system reset (5), the reset pulse length, stage 0 on
const S3_WDT_ON = ((1 << 31) | (5 << 28) | (1 << 8) | 2) >>> 0;

function sleep(ms) {
  return new Promise((r) => setTimeout(r, ms));
}

export class EspSession {
  constructor(port, log) {
    this.port = port;
    this.log = log;
    this.loader = null;
    this.transport = null;
  }

  async connect() {
    const log = this.log;
    const terminal = { clean() {}, writeLine: (s) => log(s), write: (s) => log(s) };
    this.transport = new Transport(this.port, false);
    this.loader = new ESPLoader({ transport: this.transport, baudrate: BAUD, romBaudrate: 115200, terminal });
    const description = await this.loader.main('default_reset');
    const chip = this.loader.chip.CHIP_NAME;
    const mac = await this.loader.chip.readMac(this.loader);
    const flashText = (await this.loader.detectFlashSize()) || '';
    const info = this.port.getInfo ? this.port.getInfo() : {};
    return {
      chip, description, mac, flashText, flashMB: flashMBFromText(flashText),
      vid: info.usbVendorId, pid: info.usbProductId,
    };
  }

  async readFlash(offset, size, onProgress) {
    return this.loader.readFlash(offset, size, (packet, got, total) => {
      if (onProgress) {
        onProgress(got, total);
      }
    });
  }

  async write(fileArray, eraseAll, onProgress) {
    await this.loader.writeFlash({
      fileArray: fileArray.map((f) => ({ data: f.data, address: f.address })),
      flashMode: 'keep',
      flashFreq: 'keep',
      flashSize: 'keep',
      eraseAll,
      compress: true,
      reportProgress: onProgress,
      calculateMD5Hash: md5Hex,
    });
  }

  // A hard reset: RTS high and DTR low hold the chip in reset for 100 ms. Then RTS goes low, and the chip starts the
  // app (DTR low keeps GPIO0 high). The hard reset of esptool-js 0.7.0 only sets RTS low, with no pulse, so the board
  // stays in the download mode. The setRTS of the Transport also sends the DTR state again: some Windows USB drivers
  // send a new RTS state only with a DTR change. The port can go away during the reset (USB console of the chip).
  // watchdog = true: a board that starts the ROM download mode at a reset with the RTS pin (the M5Stack StopWatch).
  // The chip starts again by its RTC watchdog (as "esptool --after watchdog_reset"); the RTS pin does not move.
  async reset(watchdog = false) {
    const t = this.transport;
    if (watchdog && this.loader && this.loader.chip.CHIP_NAME === 'ESP32-S3') {
      this.log('Reset with the watchdog of the chip.');
      const l = this.loader;
      try {
        await l.writeReg(S3_WDT_PROTECT, S3_WDT_KEY);
        await l.writeReg(S3_WDT_CONFIG1, 2000);
        await l.writeReg(S3_WDT_CONFIG0, S3_WDT_ON);
        await l.writeReg(S3_WDT_PROTECT, 0);
        await sleep(500);
      } catch (e) {
        // (the USB port can go away when the chip starts again: that is not a fault)
        this.log('The port closed at the watchdog reset (' + e.message + ').');
      }
      return;
    }
    this.log('Hard reset with the RTS pin.');
    await t.setDTR(false);
    await t.setRTS(true);
    await sleep(RESET_MS);
    await t.setRTS(false).catch(() => {});
  }

  async close() {
    if (this.transport) {
      await this.transport.disconnect().catch(() => {});
    }
  }
}
