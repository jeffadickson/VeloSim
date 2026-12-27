# Run Hunter on another PC

For a PC with Windows 11, 30 GB of free disk and a processor from 2013 or later (it needs AVX2). WSL and the other tools are installed if they are missing.

## Install

1. On the other PC, sign in to GitHub in the browser and open <https://github.com/jeffadickson/VeloSim>. Click **Code**, then **Download ZIP**.
2. Right-click the ZIP file, choose **Extract All**, and open the folder `tools\Hunter` in it.
3. Double-click `setup.cmd`. Windows may ask whether to run it, because it was downloaded.
4. Read the list. `MISSING` is what it will install, and it says what needs administrator rights. Type `y` and press Enter.
5. If WSL was missing, it asks you to restart Windows. Do that, then double-click `setup.cmd` again. It goes on where it stopped.
6. If a GitHub sign-in opens, sign in with the account that can read VeloSim.

The installation takes 15 minutes or more, mostly downloads. Then Hunter's window opens. It builds VeloSim first, and after that it tests designs. Hunter starts with
Windows from then on, runs day and night, and takes new versions of VeloSim by itself.

If something fails, run `setup.cmd` again. It keeps what is done.

## Use

- **Window:** P pauses, R resumes, S stops, F shows the failures, Q closes the window, and Hunter goes on. To open it again, run `Hunter` from the Startup folder
  (press Win+R and type `shell:startup`).
- **Results:** they go to the branch `hunter-results` every half hour, and Hunter on Jeff's PC adds them to its own list with the name of the PC. Nothing to copy.
- **Without GitHub for the results:** run `setup.cmd -ResultsInFile` in a terminal the first time. Then `results-NAME.tar.gz` in the folder `Hunter` of your user folder has
  everything. Attach that file in the VeloSim project.
- **Only check what is missing:** `setup.cmd -Check`. It installs nothing.

## Remove

Stop Hunter with S, then run these in PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File "$env:USERPROFILE\Hunter\hunter.ps1" -Uninstall
wsl --unregister Hunter
```

The second one deletes the Ubuntu that the setup made, with all that is in it. Git and WSL stay.

## What was tried

- On 2026-12-27 the setup installed everything in a new Ubuntu on Jeff's PC, in 15 minutes. WSL, Git and the GitHub sign-in were there already.
- Hunter ran there, and a find went over GitHub to Jeff's PC and its verdict back.
- Not tried yet: a PC without WSL or Git, the restart in between, and a first GitHub sign-in.
