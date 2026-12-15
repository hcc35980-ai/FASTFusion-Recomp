# FAST Fusion Recomp for Android · 1.0.0

![Port Genkai on Snapdragon 8 Elite](fusion/android/port-genkai.jpg)

Race with touch controls, gyro steering or a controller. This ARM64 release needs Android 11 or newer, Vulkan 1.3 and a mid- to high-end phone. Tested on Snapdragon 8 Elite.

[**Android APK**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.0-Android-arm64.apk) · [**Windows launcher with Android export**](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.2-Windows-x64.zip)

## What's new on mobile

- **Touch racing.** Slide up on Gas to lock acceleration. Tap again to release. Steer with your left thumb and slide to the outer edge to lean. Use Start and Skip for the two-button prompts.
- **Gyro or gamepad.** Add motion steering without losing your touch layout. In Auto, a recognized controller hides the touch buttons and disconnecting it brings them back.
- **Four graphics presets.** Start with Balanced at 30 FPS. Try Performance for steadier pacing or Quality for more detail. Ultra renders at native resolution. Lower presets support FSR 1.
- **Unlimited Boost.** Choose **Game → Quick settings → Unlimited Boost** before launch. Practice runs leave progress and records unchanged. Restart the game after changing it in the in-game Game tab.
- **Track fixes.** This release addresses missing road sections on Kuiper Outpost, a command memory crash on Chuoku Circuit and the clipped countdown ring.

| Quality preset in the launcher | Quality with the performance overlay |
|:---:|:---:|
| ![Display settings](fusion/android/settings.jpg) | ![Quality sample](fusion/android/quality.jpg) |

On the 2688 × 1216 test phone, the launcher estimated a 1176 × 532 base 3D view. The overlay showed 2016 × 912 at 30 FPS in this sample. Performance varies by track, driver and temperature.

## Set up Android with the Windows launcher

1. Download the [Windows ZIP](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.2-Windows-x64.zip) and [Android APK](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.0-Android-arm64.apk). Extract the ZIP to a new folder on your PC and open **FAST Fusion.exe**.
2. Select your own FAST Fusion 1.4 game files. Wait for the first Windows build to finish. On the Play screen, choose **Build for Android → Build game pack**. If you have Windows 1.0.1, open **Settings → Game** to find **Build for Android**. Keep the launcher open until it says **Ready to copy**.
3. Choose **Open folder**. Copy **FAST Fusion-Android.fastpack** from Downloads to your phone’s Downloads folder using USB or LocalSend. Allow at least 9 GB free on the phone before copying.
4. Install and open the APK. Tap **Select game pack** and choose the local .fastpack. Wait for **Game files ready**, then tap **Play**. The first launch prepares shaders. On the Snapdragon 8 Elite test phone this took about 83 seconds, then about 9 seconds on the next launch. Timings vary by device.

**Upgrading from Preview 1?** Install the new APK over the preview and build a fresh pack with Windows v1.0.2. The old pack uses a different code ID. Keep your pack private. No game data is included in the downloads.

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
- **Still to verify.** Physical Bluetooth controllers, multiplayer and other GPU families. Controller connection and disconnection used a virtual gamepad.
- **Other platforms.** [Windows remains stable](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.2-Windows-x64.zip). The [Linux AppImage](https://github.com/hcc35980-ai/FASTFusion-Recomp/releases/download/v1.0.2/FASTFusion-v1.0.0-Linux-Experimental-x86_64.AppImage) is experimental. Physical Steam Deck testing is pending.

## Touch controls

| Buttons · slide to the edge to lean | Touch zones · hold a side for two seconds |
|:---:|:---:|
| ![Buttons layout](fusion/android/buttons.jpg) | ![Touch zones layout](fusion/android/zones.jpg) |

Choose **Controls → Race layout** in the launcher or **Touch controls → Race layout** in game. Both layouts support gyro steering. Tap the arrow and pencil during a race to customize positions and sizes. Slide up from Gas to lock acceleration. Jump and Switch give a short vibration when enabled.

- Tap Start on the title screen. Use the D-pad, OK and Back to navigate. Tap Skip during a track flyover.
The larger Boost button sits under your right thumb. Gas is just above and to the right. Slide up from Gas to lock acceleration, then tap Gas to release it.

- **Buttons** is the default. Slide to the outer edge to lean. Switch sits above Jump.
- **Touch zones** divides the lower left into two steering regions. Hold one side for two seconds to lean. Crossing the divider restarts the timer. Jump sits above Switch.
- **Gas** stays above Boost. Start on Gas and swipe up to lock. Tap Gas again to release. The strip above Gas only responds to a swipe starting on Gas.
- **Switch and Jump** give a short tactile pulse when vibration is enabled. Android system haptic settings also apply.
- Choose a layout in **Controls** or in-game **Touch controls**. Use the top-right arrow to open the toolbar, edit the layout or access settings.
- Enable **Gyro steering** in launcher Controls or in-game Touch controls. Your button layout stays the same. Adjust sensitivity, dead zone and inversion there. Choose Recenter and hold the phone steady as driving resumes. Motion falls back to tilt if there is no gyroscope.

## Controller and practice

Connect a gamepad over USB or Bluetooth. Auto hides touch controls while a recognized gamepad is connected. Disconnect to restore them. Choose Always if you also want the touch layout. Use the D-pad and lower face button to navigate the launcher.

Turn on **Unlimited Boost** under **Game → Quick settings** before starting the game for practice. Boost refills automatically. Game progress and times are not saved in this mode. Restart the game after changing this option during a race.

## Graphics

Balanced targets 30 FPS by default. Try Performance if frame times are uneven. Use Quality or Ultra only if your device can sustain the extra load. Ultra uses native resolution. Frame generation is off.

## Source code

The [Android source tag](https://github.com/hcc35980-ai/FASTFusion-Recomp/tree/v1.0.0-android) contains the mobile runtime and build instructions. The Windows launcher builds the game pack locally.
