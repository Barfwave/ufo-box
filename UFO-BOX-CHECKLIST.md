# UFO BOX: build and flash checklist (Windows + Ubuntu in WSL)

The Barfware release folder you have is only the finished package. To build UFO BOX you need the JieLi compiler and three SDK files. Do the steps in order and tick them off. If any step prints an error, copy the text and paste it to Claude.

## A. Get the files (Windows)
- [ ] 1. Download `barfbeat-source.zip` from the chat and put it in `C:\Users\eisen\Downloads`.
- [ ] 2. Open **Ubuntu** (Start menu). Check it works: type `echo hi`.

## B. Set up Ubuntu (one time, about 10 minutes)
Type each line, press Enter, wait for it to finish.
- [ ] 3. `sudo apt update && sudo apt install -y python3 python3-pip python3-pil unzip git curl xz-utils zip`
- [ ] 4. Unpack the source in Ubuntu's own home (not in /mnt/c, that is slow):
  `mkdir -p ~/barfbeat && cd ~/barfbeat && unzip /mnt/c/Users/eisen/Downloads/barfbeat-source.zip`
- [ ] 5. The JieLi compiler (a big download, a few hundred MB): `cd ~/barfbeat && sh tools/get_toolchain.sh`
  It ends with a line starting `JIELI_TOOLCHAIN=`. (If the download is refused, tell Claude; the address may need another route.)
- [ ] 6. The JieLi SDK, only three files of it are used:
  `git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK`
  (If gitee is blocked for you, tell Claude.)

## C. Build
- [ ] 7. `cd ~/barfbeat`
- [ ] 8. `FELUCCA_SLICE=0 ./build.sh --release 1.0`
  (SLICE is switched off the way Sloop 2.8.5 does it: with it on, the image does not fit the app slot.)
- [ ] 9. Success looks like a line `package  build/felucca-1.0.fwsc ...` (the file may be named barfbeat-...). If the build says an error or "does not fit", copy the last 30 lines to Claude.
- [ ] 10. Copy the package to Windows: `cp build/*.fwsc /mnt/c/Users/eisen/Downloads/`

## D. Flash the FM-1
- [ ] 11. Back up first: your current firmware and projects stay on the unit only until flashed. (Barfware is on the amp, not the FM-1, so nothing of that is touched.)
- [ ] 12. Plug the FM-1 into the computer by USB, directly (not through a hub or the iPhone).
- [ ] 13. Open Chrome or Edge on the installer page for Sloop's package format. If you have no installer page yet: in Ubuntu, `cd ~/barfbeat && python3 web/make_site.py build/felucca-1.0.fwsc 1.0 build/site && python3 -m http.server 8766 --bind 127.0.0.1 --directory build/site` and open `http://localhost:8766/webapp/installer/` (keep that window open during the install).
- [ ] 14. Pick the package file and install. Do not unplug until it says done.
- [ ] 15. The unit restarts: the boot splash should say UFO BOX with the Barfware face.

## E. First try on the FM-1
- [ ] 16. Press play: a rock beat should play. Tap ARP: the drummer knobs appear (STYLE, CMPLX, INTENS, FEEL). Tap ARP again for the next bank.
- [ ] 17. TRACKS screen, KNOB 1: switch between MAIN KIT and PERCUSSION.
- [ ] 18. Write down anything odd (sound, screen, buttons) and send it to Claude.

## Warnings
- This is untested on a real FM-1. If you are on Loaf Breaker now, the installer may refuse it (it installs over the original firmware or over Sloop-family firmware). Tell Claude what the installer says.
- You can go back to Sloop or the original firmware with the same installer.
