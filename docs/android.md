# FAST Fusion Recomp for Android

Experimental preview for ARM64 phones running Android 11 or newer. A mid- to high-end device with a Vulkan 1.3 driver is required. Tested on Snapdragon hardware. GPU model, driver and available memory matter even on phones with the same display resolution.

| Test device | Observed result |
| --- | --- |
| Snapdragon 8 Elite (NX789J), Adreno 830, 2688 x 1216 | Start with Balanced. The Quality screenshot shows 30 FPS at 2016 × 912 on the render overlay with FSR 1. The launcher estimates a 1176 × 532 base 3D view. These readings describe different rendering stages. This is one sample, not a guaranteed frame rate. |
| 2201116PI, Adreno 619, 2400 x 1080 | Unsupported. The stock driver lacks Vulkan 1.3. A Turnip test showed severe rendering errors and about 6 FPS at 600 x 270. The phone rebooted during an earlier test. The cause is unresolved. |

## Prepare your game on a Windows PC

1. Extract the matching Windows Android pack builder to a separate folder. Open FAST Fusion.exe and select your own FAST Fusion files with the 1.4 update.
2. After verification, choose **Build for Android** on the Play page. Leave the launcher open until it finishes writing the .fastpack to Downloads. Select **Open folder**.
3. Copy that file to the phone. Keep space for both the pack and its extracted files, allow at least 9 GB free before transfer.
4. Install the matching APK and open it. Choose **Select game pack** if the app does not find the file automatically. The import percentage shows how much data has been copied. Wait for **Game files ready**, then tap **Play**.

The APK only imports PC-built packs. If the app rejects the code ID, create a new pack with the matching Windows builder. The pack contains your own game data. Keep it private. Neither download includes game files.

## Touch controls

- Tap Start on the title screen. Use the D-pad, OK and Back to navigate. Tap Skip during a track flyover.
- Gas is above Boost. Switch is above Jump. With Slide to lock selected, slide up from Gas to hold acceleration and tap Gas again to release.
- Steer with the left and right buttons. Slide to the outer edges to lean. Use the top-right arrow to open the toolbar, edit the layout or access settings.
- Enable **Gyro steering** in launcher Controls or in-game Touch controls. Your button layout stays the same. Adjust sensitivity, dead zone and inversion there. Choose Recenter and hold the phone steady as driving resumes. Motion falls back to tilt if there is no gyroscope.

## Controller and practice

Connect a gamepad over USB or Bluetooth. Auto hides touch controls while a recognized gamepad is connected. Disconnect to restore them. Choose Always if you also want the touch layout. Use the D-pad and lower face button to navigate the launcher.

Turn on **Unlimited Boost** under **Game → Quick settings** before starting the game for practice. Boost refills automatically. Game progress and times are not saved in this mode. Restart the game after changing this option during a race.

## Graphics

Balanced targets 30 FPS by default. Try Performance if frame times are uneven. Use Quality or Ultra only if your device can sustain the extra load. Ultra uses native resolution. Frame generation is off.

## Developer build

Use JDK 17, Android SDK 36, NDK 30.0.16248370 and CMake 3.30.4. Run the runtime dependency script android/deps/build_deps.sh, then run ./gradlew assembleDebug from android. The APK build excludes the on-device code generator and compiler. Keep release signing keys outside the repository.
