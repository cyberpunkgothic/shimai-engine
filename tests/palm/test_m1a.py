"""Milestone 1a in the Palm TX simulator: the ARM block (as sharm.dll), the engine's memory, the
compositor's test card at 3/4 in landscape.

    python tests/palm/test_m1a.py [--sim NAME] [--keep]

Builds the test build (make EXTRA=-DSHIMAI_TEST, which starts itself after a reset when
/SHIMAI/autorun.txt is on the card), puts JAST.FNT from the 3SIS folder (local_games.txt) on the
simulator's card, starts the simulator, installs the app, resets, waits for the report in
/SHIMAI/m1a.txt and saves the simulator's window at each page (build/palm/shots/).
Speed means nothing here: judge it on the TX.  --keep leaves the simulator open.  --sim: the
folder of the simulator under PalmDev/simulators ("Palm TX", the default; "Palm LifeDrive";
"Palm Tungsten T", which must refuse the app: there it only looks for the refusal).
(The simulator scripts in tools/palm/sim are Interstellar Salvage's.)
"""
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SIMS = Path(os.environ["LOCALAPPDATA"]) / "Programs" / "PalmDev" / "simulators"
SIM = SIMS / (sys.argv[sys.argv.index("--sim") + 1] if "--sim" in sys.argv else "Palm TX")
CARD = SIM / "Card1"
SHOTS = ROOT / "build" / "palm" / "shots"
PRC = ROOT / "build" / "palm" / "app_test" / "Shimai.prc"
MENU_SOFT_RESET, MENU_INSTALL = 304, 40020


def ps(script, *args):
    r = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                        str(ROOT / "tools" / "palm" / "sim" / script), *args], capture_output=True, text=True)
    return (r.stdout + r.stderr).strip()


def sims_running():
    r = subprocess.run(["tasklist", "/FI", "IMAGENAME eq PalmSim.exe", "/FO", "CSV", "/NH"],
                       capture_output=True, text=True)
    return [line for line in r.stdout.splitlines() if "PalmSim" in line]


def game_dir(name):
    for line in (ROOT / "local_games.txt").read_text().splitlines():
        d = Path(line.strip()) / name
        if line.strip() and d.is_dir():
            return d
    sys.exit("no %s folder under local_games.txt's folders" % name)


def main():
    keep = "--keep" in sys.argv
    if sims_running():
        sys.exit("A Palm simulator is already open (it may be in use): close it and run again.")
    subprocess.run(["bash", str(ROOT / "tools" / "palm" / "arm_build.sh")], check=True)
    subprocess.run(["cmd", "/c", str(ROOT / "tools" / "palm" / "sim_dll.bat")], check=True,
                   capture_output=True)
    env = dict(os.environ, MSYS_NO_PATHCONV="1")
    subprocess.run(["wsl.exe", "-d", "Ubuntu-24.04", "--", "make", "-C",
                    "/mnt/c/Projects/shimai-engine/src/palm/app", "OUT=../../../build/palm/app_test",
                    "EXTRA=-DSHIMAI_TEST"], check=True, env=env)
    (CARD / "SHIMAI" / "3SIS").mkdir(parents=True, exist_ok=True)
    shutil.copy(game_dir("3SIS") / "JAST.FNT", CARD / "SHIMAI" / "3SIS" / "JAST.FNT")
    log = CARD / "SHIMAI" / "m1a.txt"
    trigger = CARD / "SHIMAI" / "autorun.txt"
    log.unlink(missing_ok=True)
    trigger.unlink(missing_ok=True)       # (only after installing: booting is a reset too)
    SHOTS.mkdir(parents=True, exist_ok=True)
    sim = subprocess.Popen([str(SIM / "PalmSim.exe")], cwd=SIM)
    try:
        time.sleep(8)
        r = ps("simcmd.ps1", "-File", str(PRC), "-Cmd", str(MENU_INSTALL)).replace("\n", " | ")
        print("install:", r)
        trigger.write_text("run\n")
        time.sleep(2)
        print("reset:", ps("post.ps1", "-Cmd", str(MENU_SOFT_RESET), "-SimPid", str(sim.pid)))
        t0 = time.time()
        while time.time() - t0 < 60 and not (log.exists() and "compositor" in log.read_text(errors="replace")):
            time.sleep(1)
        for name, wait in (("page1", 2), ("page2", 4), ("card", 6)):
            time.sleep(wait)
            print(ps("shot.ps1", "-Out", str(SHOTS / ("m1a_%s_%s.png" % (SIM.name.replace(" ", ""), name)))))
        time.sleep(2)
        print(log.read_text(errors="replace") if log.exists() else "no log")
    finally:
        trigger.unlink(missing_ok=True)
        if not keep:
            sim.kill()


if __name__ == "__main__":
    main()
