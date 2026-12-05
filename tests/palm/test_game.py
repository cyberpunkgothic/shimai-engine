"""A game in a Palm simulator (The Three Sisters' Story unless --game says).

    python tests/palm/test_game.py [--game FOLDER] [--choose N] [--sim NAME] [--secs N] [--resume]
                                   [--music cd] [--switch] [--keep]

--game: the folder (under local_games.txt's folders: 3SIS, 3sister, Sakura, runaway) copied to
the card as /SHIMAI/FOLDER/ and played without the app asking which (autorun.txt "game FOLDER").
--choose N: the app's list of games shown (every game already on the card), row N played after
8 s (autorun.txt "choose N"; a screenshot of the list in shots/choose_<sim>.png).

Builds the test build (make EXTRA=-DSHIMAI_TEST: it starts itself after a reset when
/SHIMAI/autorun.txt is on the card, and then plays by itself, a key every 3 s and the first
choice in each menu), copies what the game reads of the 3SIS folder (local_games.txt) to the
simulator's card as /SHIMAI/3SIS/ (the program, the font, GRA/, OVL/), starts the simulator,
installs the app, resets, and saves the simulator's window every 5 s for N seconds (default
90) in build/palm/shots/game_<sim>_<secs>.png; then prints /SHIMAI/log.txt (with the
music's loudest sample every 10 s: "music peak", the simulator's build only).
Speed means nothing here: judge it on the TX.  --sim: the simulator's folder under
PalmDev/simulators ("Palm TX", the default; "Palm LifeDrive").  --keep leaves it open.
--resume: puts a resume (/SHIMAI/Saves/3SIS/RESUME.000: every variable 0, the first script
SK_101) on the card, so the game should skip the title and prologue and start in the first scene
("resumed" in the log); without it any resume is removed first.  --music cd: the CD music
(the recordings copied too, and /SHIMAI/Saves/3SIS/shimai.ini saying "music=cd"; without it the
file is removed, so FM).  --switch: the recordings copied, and the app's test hook works its
menu by the clock (main.c testTick: CD at 6 s, the menu open 20-27 s, FM at 35 s, CD at 50 s);
the log's "music: ... (menu)" and "song ..." lines show what each switch did.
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
GAME = sys.argv[sys.argv.index("--game") + 1] if "--game" in sys.argv else "3SIS"
GAME_ID = {"3SIS": "3SIS", "3sister": "3SIS-1.0", "Sakura": "Sakura", "runaway": "Runaway"}.get(GAME, GAME)
SECS = int(sys.argv[sys.argv.index("--secs") + 1]) if "--secs" in sys.argv else 90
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


def copy_game(src, dst, cd):
    """What the game reads: the program, the font, the pictures and the scripts, the music
    driver (PMDIBM.COM), and the songs (.M); with cd, the recordings (.mp3) too."""
    dst.mkdir(parents=True, exist_ok=True)
    for f in src.iterdir():
        if f.is_file() and f.suffix.upper() in (".EXE", ".FNT", ".COM", ".M"):
            if not ((dst / f.name).exists() and (dst / f.name).stat().st_size == f.stat().st_size):
                shutil.copy(f, dst / f.name)
        elif f.is_file() and f.suffix.upper() in (".GRA", ".OVL") and not (dst / f.name).exists():
            shutil.copy(f, dst / f.name)                 # (Runaway City's are beside the program)
        elif cd and f.is_file() and f.suffix.lower() == ".mp3" and not (dst / f.name).exists():
            shutil.copy(f, dst / f.name)
        elif f.is_dir() and f.name.upper() in ("GRA", "OVL"):
            (dst / f.name).mkdir(exist_ok=True)
            for g in f.iterdir():
                if g.is_file() and not (dst / f.name / g.name).exists():
                    shutil.copy(g, dst / f.name / g.name)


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
                    "EXTRA=-DSHIMAI_TEST"], check=True, env=env, capture_output=True)
    cd = "--music" in sys.argv and sys.argv[sys.argv.index("--music") + 1] == "cd"
    switch = "--switch" in sys.argv
    copy_game(game_dir(GAME), CARD / "SHIMAI" / GAME, cd or switch)
    ini = CARD / "SHIMAI" / "Saves" / GAME_ID / "shimai.ini"
    ini.unlink(missing_ok=True)
    if cd:
        ini.parent.mkdir(parents=True, exist_ok=True)
        ini.write_bytes(b"music=cd\r\n")
    log = CARD / "SHIMAI" / "log.txt"
    trigger = CARD / "SHIMAI" / "autorun.txt"
    log.unlink(missing_ok=True)
    resume = CARD / "SHIMAI" / "Saves" / GAME_ID / "RESUME.000"
    resume.unlink(missing_ok=True)
    if "--resume" in sys.argv:
        d = bytearray(538)
        d[518:518 + 10] = b"SK_101.OVL"
        resume.parent.mkdir(parents=True, exist_ok=True)
        resume.write_bytes(bytes(d))
    trigger.unlink(missing_ok=True)       # (only after installing: booting is a reset too)
    SHOTS.mkdir(parents=True, exist_ok=True)
    tag = SIM.name.replace(" ", "")
    sim = subprocess.Popen([str(SIM / "PalmSim.exe")], cwd=SIM)
    try:
        time.sleep(8)
        print("install:", ps("simcmd.ps1", "-File", str(PRC), "-Cmd", str(MENU_INSTALL)).replace("\n", " | "))
        how = ("choose %s" % sys.argv[sys.argv.index("--choose") + 1]) if "--choose" in sys.argv else "game " + GAME
        if "--titlequit" in sys.argv:                   # the title's END, then the list's row N
            how += " titlequit choose %s" % sys.argv[sys.argv.index("--titlequit") + 1]
        trigger.write_text("run %s%s\n" % (how, " switch" if switch else ""))
        time.sleep(2)
        print("reset:", ps("post.ps1", "-Cmd", str(MENU_SOFT_RESET), "-SimPid", str(sim.pid)))
        t0 = time.time()
        if "--choose" in sys.argv:                      # the list, before it chooses
            time.sleep(10)
            ps("shot.ps1", "-Out", str(SHOTS / ("choose_%s.png" % tag)))
        while time.time() - t0 < 60 and not (log.exists() and "game:" in log.read_text(errors="replace")):
            time.sleep(1)
        t0 = time.time()
        while time.time() - t0 < SECS:
            time.sleep(5)
            ps("shot.ps1", "-Out", str(SHOTS / ("game_%s_%03d.png" % (tag, time.time() - t0))))
        print(log.read_text(errors="replace") if log.exists() else "no log")
    finally:
        trigger.unlink(missing_ok=True)
        if not keep:
            sim.kill()


if __name__ == "__main__":
    main()
