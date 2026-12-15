# FAST Fusion Recomp for Android · Preview 1

![Port Genkai on Snapdragon 8 Elite](fusion/android/port-genkai.jpg)

Race with touch controls, gyro steering or a controller. This experimental ARM64 release needs Android 11 or newer, Vulkan 1.3 and a mid- to high-end phone. Tested on Snapdragon 8 Elite.

[**Install the Android APK**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v0.2.1-android-preview.1/FASTFusion-v0.2.1-Android-arm64.apk) · [**Get the Windows pack builder**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v0.2.1-android-preview.1/FASTFusion-Android-Pack-Builder.zip)

## What's new on mobile

- **Touch racing.** Slide up on Gas to lock acceleration. Tap again to release. Steer with your left thumb and slide to the outer edge to lean. Use Start and Skip for the two-button prompts.
- **Gyro or gamepad.** Add motion steering without losing your touch layout. In Auto, a recognized controller hides the touch buttons and disconnecting it brings them back.
- **Four graphics presets.** Start with Balanced at 30 FPS. Try Performance for steadier pacing or Quality for more detail. Ultra renders at native resolution. Lower presets support FSR 1.
- **Unlimited Boost.** Choose **Game → Quick settings → Unlimited Boost** before launch. Practice runs leave progress and records unchanged. Restart the game after changing it in the in-game Game tab.
- **Track fixes.** This preview addresses missing road sections on Kuiper Outpost, a command memory crash on Chuoku Circuit and the clipped countdown ring.

| Quality preset in the launcher | Quality with the performance overlay |
|:---:|:---:|
| ![Display settings](fusion/android/settings.jpg) | ![Quality sample](fusion/android/quality.jpg) |

On the 2688 × 1216 test phone, the launcher estimated a 1176 × 532 base 3D view. The overlay showed 2016 × 912 at 30 FPS in this sample. Performance varies by track, driver and temperature.

## From Windows to your phone

Get the Android APK and the Windows pack builder ZIP from the same Android preview. The older Windows 0.2.0 download lacks Android export.

1. **Windows PC** - Extract the ZIP into a new folder. Open FAST Fusion.exe and select your own FAST Fusion 1.4 game files. Wait for verification.
2. **Play > Build for Android** - Choose Build game pack and leave the launcher open. When it says Ready to copy, choose Open folder.
3. **Copy one file** - Send Downloads/FAST Fusion-Android.fastpack to your phone with USB or LocalSend. Keep the file intact and private. Allow 9 GB free before transfer.
4. **Phone** - Install the matching APK, open it and tap Select game pack. Pick the .fastpack file. Wait for Game files ready, then tap Play. Start with Balanced.

Both downloads require your own FAST Fusion 1.4 files. Keep your game pack private.

## Android gameplay gallery

We tested **all 15 tracks** in Time Attack on Android. Here are a few highlights.

| Port Genkai - Boost | Chuoku Circuit - Standard |
|:---:|:---:|
| ![Port Genkai](fusion/android/port-genkai.jpg) | ![Chuoku Circuit](fusion/android/chuoku-circuit.jpg) |

| Nensho Crater - Boost | Tempesta - Standard |
|:---:|:---:|
| ![Nensho Crater](fusion/android/nensho-crater.jpg) | ![Tempesta](fusion/android/tempesta.jpg) |

| Mori Icepark - Boost | Vanilla Haze - Standard |
|:---:|:---:|
| ![Mori Icepark](fusion/android/mori-icepark.jpg) | ![Vanilla Haze](fusion/android/vanilla-haze.jpg) |

| Sunahara Plains - Boost | Zenshoh Habitat - Standard |
|:---:|:---:|
| ![Sunahara Plains](fusion/android/sunahara-plains.jpg) | ![Zenshoh Habitat](fusion/android/zenshoh-habitat.jpg) |

| Ship selection | Track selection |
|:---:|:---:|
| ![Ship selection](fusion/android/ship-selection.jpg) | ![Track selection](fusion/android/track-selection.jpg) |

## Testing and limits

Automated Time Attack runs reached the end of lap three on all 15 tracks across development builds on a Snapdragon 8 Elite with Adreno 830. Championship and Super Hero Mode reached races. These runs check race progression. Visual issues may remain.

- **Unsupported test device.** The Adreno 619 phone lacked Vulkan 1.3 on its stock driver. It rebooted during testing and showed severe graphics errors at reduced load with an alternate driver. The reboot cause is unknown.
- **Still to verify.** Physical Bluetooth controllers, multiplayer, other GPU families and a clean installation of the final signed APK. Controller connection and disconnection used a virtual gamepad.
- **Separate releases.** [Windows remains stable](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/latest). The [Linux AppImage](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/tag/v0.2.0-linux-preview.2) is experimental. Physical Steam Deck testing is pending.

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
