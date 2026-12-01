"""The test of the background services of the watchers (tfn/watch.h watch_service) and of the alerts
(tfn/notify.h tfn_notify_alert) in the simulator, with HOME FRONT and a fake source (no network):

  python simulator/test_service.py              # build the simulator, then the test
  python simulator/test_service.py --no-build   # use the library of the last build

The settings file of HOME FRONT (/data/oref.cfg) turns the watch on for one place, with "url file:/data/oref_fake.json":
the service of the app reads that file in each tick in place of the network. The test, on the fixed clock:
  1. the service starts (the log: "a background service");
  2. DICE is open; a fake alert for the place comes into the file: HOME FRONT opens with the argument "alert" (the log:
     "alert of HOME FRONT"), /data/oref_last.txt has the alert;
  3. the same alert again: nothing more (an alert acts once);
  4. the screen goes off (no touch for a long time); a new fake alert: the screen comes on and HOME FRONT opens again.
Exit code 0 = all good.
"""
import argparse
import json
import os
import shutil
import sys

import tfnsim as T

PLACE = "תל אביב - מרכז העיר"


def fake(data, alert_id):
    body = {"id": str(alert_id), "cat": "1", "title": "ירי רקטות וטילים", "data": [PLACE, "חולון"],
            "desc": "היכנסו למרחב המוגן"}
    (data / "data" / "oref_fake.json").write_text(json.dumps(body, ensure_ascii=False), encoding="utf-8")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-build", action="store_true", help="do not build (use the library of the last build)")
    a = p.parse_args()
    import build
    try:
        dll = build.lib_path("all") if a.no_build else build.build("all")
    except build.BuildError as e:
        print(f"Build failed: {e}", file=sys.stderr)
        return 1
    data = T.OUT / "service-data"
    shutil.rmtree(data, ignore_errors=True)
    (data / "data").mkdir(parents=True)
    (data / "data" / "oref.cfg").write_text("on 1\nsound 1\nupdates 1\nvol 80\nurl file:/data/oref_fake.json\n"
                                            "place " + PLACE + "\n", encoding="utf-8")
    board = T.Board(dll, data, headless=True, fixed=1)
    fails = []
    log = []

    def check(ok, what):
        print(("OK    " if ok else "FAIL  ") + what, flush=True)
        if not ok:
            fails.append(what)

    def run(ms):
        board.run(ms)
        log.append(board.log())
        return "".join(log)

    def wait_app(name, ms):
        for _ in range(ms // 250):
            run(250)
            if board.app() == name:
                return True
        return False

    if "HOME FRONT" not in board.apps:
        print("FAIL  HOME FRONT is not in the build", flush=True)
        os._exit(1)
    text = run(4000)
    check("HOME FRONT: a background service" in text, "the service of HOME FRONT starts")
    # 2. an alert while another app is open
    check(board.open("DICE") and wait_app("DICE", 3000), "DICE opens")
    fake(data, 1001)
    check(wait_app("HOME FRONT", 8000), "an alert while DICE is open: HOME FRONT opens (now: %s)" % board.app())
    text = run(1000)
    check("alert of HOME FRONT" in text, "the log has the alert")
    last = (data / "data" / "oref_last.txt").read_text(encoding="utf-8", errors="replace") \
        if (data / "data" / "oref_last.txt").exists() else ""
    check("id 1001" in last and PLACE in last, "/data/oref_last.txt has the alert")
    # 3. the same alert again: it acts once
    n0 = text.count("alert of HOME FRONT")
    check(board.open("DICE") and wait_app("DICE", 3000), "DICE opens again")
    text = run(8000)
    check(text.count("alert of HOME FRONT") == n0 and board.app() == "DICE", "the same alert does not act again")
    # 4. the screen off, then a new alert
    dark = False
    for _ in range(120):
        run(5000)
        if board.backlight() == 0:
            dark = True
            break
    check(dark, "the screen goes off with no touch (at %d s)" % (board.now_ms() // 1000))
    fake(data, 1002)
    opened = wait_app("HOME FRONT", 8000)
    run(500)
    check(opened, "an alert with the screen off: HOME FRONT opens (now: %s)" % board.app())
    check(board.backlight() > 0, "an alert with the screen off: the screen comes on (backlight %d)" % board.backlight())
    s, why = board.state()
    check(s == T.RUN, "the firmware runs (%s)" % why)
    print("SERVICE TEST %s" % ("OK" if not fails else "FAILED: %d" % len(fails)), flush=True)
    os._exit(0 if not fails else 1)


if __name__ == "__main__":
    sys.exit(main())
