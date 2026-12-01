// The board kinds of TFN OS: the facts that the flasher needs to find and check a board.
// A kind name is the same text that the firmware prints in the console line of "ota" ("board <kind>, ...").

export const ESPRESSIF_VID = 0x303a;
export const WCH_VID = 0x1a86;

export const BOARDS = [
  {
    kind: 'lcd349',
    name: 'Waveshare ESP32-S3-Touch-LCD-3.49',
    short: 'ESP32-S3-Touch-LCD-3.49',
    chip: 'ESP32-S3',
    flashMB: 16,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '640 x 172 bar',
    shot: 'img/screens/cyc_lcd349_1.webp',
    web: true,
  },
  {
    kind: 'cores3',
    name: 'M5Stack CoreS3 / CoreS3 SE',
    short: 'CoreS3 / CoreS3 SE',
    chip: 'ESP32-S3',
    flashMB: 16,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '320 x 240',
    shot: 'img/screens/cyc_cores3_1.webp',
    web: true,
  },
  {
    kind: 'am18',
    name: 'Waveshare ESP32-S3-Touch-AMOLED-1.8',
    short: 'ESP32-S3-Touch-AMOLED-1.8',
    chip: 'ESP32-S3',
    flashMB: 16,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '368 x 448 AMOLED',
    shot: 'img/screens/cyc_am18_1.webp',
    web: true,
  },
  {
    kind: 'am175',
    name: 'Waveshare ESP32-S3-Touch-AMOLED-1.75C',
    short: 'ESP32-S3-Touch-AMOLED-1.75C',
    chip: 'ESP32-S3',
    flashMB: 32,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '466 x 466 round AMOLED',
    shot: 'img/screens/cyc_am175_1.webp',
    web: true,
  },
  {
    kind: 'watcher',
    name: 'Seeed SenseCAP Watcher',
    short: 'SenseCAP Watcher',
    chip: 'ESP32-S3',
    flashMB: 32,
    usb: [{ vid: WCH_VID, pid: 0x55d2 }],
    screen: '412 x 412 round',
    shot: 'img/screens/cyc_watcher_1.webp',
    web: true,
  },
  {
    kind: 'tab5',
    name: 'M5Stack Tab5',
    short: 'Tab5',
    chip: 'ESP32-P4',
    flashMB: 16,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '1280 x 720',
    shot: 'img/screens/cyc_tab5_1.webp',
    web: true,
    // (the table of the Tab5 keeps the first slot for a boot menu: TFN OS is in ota_0, after the otadata)
    appOffset: 0x120000,
    otadataOffset: 0x110000,
  },
  {
    kind: 'crow7',
    name: 'Elecrow CrowPanel Advance 7.0',
    short: 'CrowPanel 7.0',
    chip: 'ESP32-S3',
    flashMB: 16,
    usb: [{ vid: WCH_VID, pid: 0x7523 }],
    screen: '800 x 480 RGB',
    shot: 'img/screens/cyc_cores3_1.webp',
    web: false,
  },
  {
    kind: 'stopwatch',
    name: 'M5Stack StopWatch',
    short: 'StopWatch',
    chip: 'ESP32-S3',
    flashMB: 16,
    usb: [{ vid: ESPRESSIF_VID, pid: 0x1001 }],
    screen: '466 x 466 round AMOLED',
    shot: 'img/screens/cyc_am175_2.webp',
    web: true,
    // (the store apps of the am175: the same round panel and the same frames)
    appKind: 'am175',
    // (a reset with the RTS pin starts the ROM download mode on this board: the page starts it with the watchdog)
    resetWatchdog: true,
  },
];

export function boardByKind(kind) {
  return BOARDS.find((b) => b.kind === kind) || null;
}
