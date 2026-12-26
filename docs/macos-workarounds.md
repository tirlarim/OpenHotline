# Workarounds for macOS

The game avoids the problems below. It does not solve them, because their causes lie in macOS or in SDL. Check them again after each update of macOS, such as 27.3 or 27.4, and note the result in the table.

| Checked on | Compressed frames | Windows after full screen | Arrow over the game | Rounded icon |
| --- | --- | --- | --- | --- |
| macOS 27.2.1 (26B131), M3 Max, SDL 3.4.22, 2026-12-19 | Broken | Broken | Broken | Broken (2026-12-20) |

## Purple stripes in full screen

**What happens without the workaround.** Purple stripes flash for a moment when the Dock, the name of an app in the Dock, or another app comes over the game in full screen. No screenshot and no recording of the screen shows them, because a capture makes macOS put the picture together in another way. A camera or your own eyes can see them.

**What we know.** Core Animation compresses the frames of a layer with `framebufferOnly = YES`, which is the default. In full screen the display reads these frames without the window server. The kernel logs `IOMFB: Decomp fail` at the same moments as the stripes, so the display fails to unpack them. Finished frames fail as well: the errors stayed when the game waited for the GPU before it showed a frame. This points to macOS and not to the rendering, but Apple has not confirmed it.

**The workaround.** `MetalView` in [`MetalView.mm`](../src/render/MetalView.mm) sets `layer_.framebufferOnly = NO`. The frames stay uncompressed, which needs more memory bandwidth. Nobody has measured how much.

**Check a new macOS.**

1. Build the release preset and close the game.
2. Run `./scripts/check_full_screen.sh` and leave the Mac alone for about two minutes. The game opens in full screen six times, with and without `--compress-frames`, and takes turns with Finder. Do not record the screen, because that hides the problem.
3. Read the last line:
   - `KEEP THE WORKAROUND`: the problem is still there. Only add a row to the table.
   - `MAYBE FIXED`: go on with step 4. No errors are not a proof. A newer macOS could also have another text for the error in its log.
   - `BROKEN`: the stripes come back even with the workaround, so it needs a new idea.
4. Run the game with compressed frames and look at the screen yourself:

   ```sh
   open -n cmake-build-release-arm64-apple/OpenHotline.app --args --room bomb-house --full-screen --compress-frames
   ```

   Move the mouse to the bottom edge, and then from app to app in the Dock for half a minute. Switch to another app and back ten times.
5. If there are no stripes, remove `layer_.framebufferOnly`, the option `--compress-frames`, the script and this section. Keep the row in the table. Older versions of macOS still have the problem, so keep the workaround while the game supports them.

## Other windows after the game closes

**What happens without the workaround.** A full-screen window has a space of its own. If the game closes there, macOS draws the app from another full-screen space, such as a browser, over the desktop. The window stays there until you minimize and restore it.

**The workaround.** `~GameWindow::State` in [`GameWindow.mm`](../src/macos/GameWindow.mm) leaves full screen first and closes the window after that. The window is invisible while it does so, because it would show up as a small window for a moment. This is a good way to close in any case, so it can stay even if macOS gets better.

**Check it after changes to the window.** Put a browser in full screen and then start the game with `--full-screen`. Press **Cmd+Q**. The desktop must show neither the browser nor a small window of the game.

## Restart of the Mac after the game closes

**What happens without the workaround.** The graphics driver can bring the whole Mac down when a program with Metal ends. This is rare and needs bad luck: one thread of Metal still has to be inside the driver, busy with the residency sets of a queue, while the kernel takes the program apart. Other programs with the same code have done it four times on macOS 27.2.1 with an M3 Max. The reports in `/Library/Logs/DiagnosticReports/panic-full-*.panic` name `IOGPUCommandQueue::set_resource_groups`. Nobody has seen it with this game, but it ended in the same way: its last act was to take the residency sets off the queue.

**The workaround.** It has three parts, and [`GpuGate.mm`](../src/render/GpuGate.mm) has two of them:

- Nobody calls `removeResidencySet:`. The atlas and the layer of the window stay on the queue, and each frame names the sets of the renderers that it uses. The build takes the call out of the backend of Dear ImGui as well.
- Every submission goes through `submit`, which counts the ones that the GPU has not answered yet.
- Before the program ends, it waits for these answers, and then until no other thread is inside the kernel. This takes about 40 ms.

A crash, `kill -9` and a memory limit of the kernel end the game without the wait. Scripts have to stop it with SIGTERM, and may send SIGKILL only after 16 seconds.

**Do not check it.** A failed check takes the Mac down, and most ends go well even without the workaround. So keep it until Apple says that the driver is repaired. New code with Metal gets its device from `openDevice` and gives its work to `submit`.

## Arrow over the game

**What happens without the workaround.** SDL hides the cursor with the cursor rectangles of AppKit. AppKit loses the request while the window becomes active or enters full screen, and the arrow stays over the crosshair. `NSCursor` alone is not enough either: in full screen the arrow came back after the mouse had touched the bottom edge of the screen, where the Dock waits.

**The workaround.** `GameWindow::State::showCursor` in [`GameWindow.mm`](../src/macos/GameWindow.mm) calls `NSCursor` itself, and also gives SDL an empty cursor. It asks twenty times per second whether the mouse is over the picture. `Window::confineMouse` keeps the mouse two points away from the edges during the game, so it does not touch them in the first place.

**Check it after an update of SDL or macOS.** Replace the body of `showCursor` with `SDL_ShowCursor` and `SDL_HideCursor`. Start the game with `--full-screen`, switch to Finder and back a few times, and look for the arrow. Then do the same with the calls of `NSCursor` only, and touch the bottom edge with the mouse. With every version the arrow must appear over the Dock.

## Rounded icon

**What happens without the workaround.** macOS 26 and later cut the icon of every app to the same rounded shape. The icon of the game is a square picture and loses its corners.

**The workaround.** `showSquareIcon` in [`GameWindow.mm`](../src/macos/GameWindow.mm) gives the picture to `NSApplication` at each start. macOS does not cut an image that a running app sets itself. Finder, and the Dock while the game is closed, still show the rounded icon of the bundle. The layered `.icon` files of Icon Composer do not help, because they are made for the rounded shape and for Liquid Glass.

**Check it after an update of macOS.** Start the game in a window and look at its icon in the Dock. It must be a square with sharp corners.
