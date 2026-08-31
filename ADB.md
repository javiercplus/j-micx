# USB ADB - Using your Android phone as a microphone

The **USB ADB** tab in j-micx lets you use your Android device as a USB microphone
via ADB (Android Debug Bridge) forwarding using the `audiosacre` helper.

## Requirements

To use USB ADB mode you need:

- `adb` (ADB client + server)
  - Ubuntu/Debian: `sudo apt install android-tools-adb`
- `audiosacre` (native ADB audio forwarding helper, built from the `audiosacre/` directory)
  - `zig build` inside `audiosacre/`, then make sure the binary is in your `PATH`
- **AudioSource app installed on your Android device** (download it from F-Droid):  
  <https://f-droid.org/packages/fr.dzx.audiosource/>
- An Android device with **USB debugging** enabled (Settings → Developer options → USB debugging)
- The `plugdev` group membership so the device is accessible over USB

## Give your user access to the device (plugdev)

On most Linux distributions, users need to belong to the `plugdev` group so they can
access Android devices over USB (via udev rules).

```bash
sudo usermod -aG plugdev $USER
```

After running the command, **log out and back in** (or reboot) for the group
change to take effect. Verify it worked with:

```bash
groups
```

You should see `plugdev` in the output.

## Setting up the phone

1. Install the **AudioSource** app on your device from F-Droid:  
   <https://f-droid.org/packages/fr.dzx.audiosource/>
2. Enable **Developer options**: Settings → About phone → tap "Build number" 7 times.
3. In **Developer options**, enable **USB debugging**.
4. Plug the phone into your PC with a USB cable and accept the debugging prompt
   on the phone ("Allow USB debugging").

## Connecting

1. Open the **USB ADB** tab in j-micx.
2. Select your device from the dropdown (or leave "Auto" to pick the first device).
3. Press **START USB AUDIO**.

When you press **START USB AUDIO**, j-micx first restarts the ADB server
(`adb kill-server` followed by `adb start-server`) to guarantee a clean connection,
then starts forwarding audio from the device.

4. Tap the microphone icon on your Android device to start recording.
5. Use **STOP AUDIO** to stop forwarding.

## Troubleshooting

| Problem | Solution |
|---------|----------|
| `adb not found in PATH` | Install it: `sudo apt install android-tools-adb` |
| Device shows `unauthorized` in the list | Accept the debugging prompt on the phone and re-plug it |
| Device doesn't show up at all | Check `adb devices`. Make sure you're in the `plugdev` group and logged in again after `sudo usermod -aG plugdev $USER` |
| `audiosacre command not found` | Build it: `cd audiosacre && zig build`, then add `audiosacre/zig-out/bin` to your `PATH` |
| No audio from the phone | Make sure the **AudioSource** app is installed on the device and tap its microphone icon |

## Command reference

j-micx runs these ADB commands for you, but you can run them manually too:

```bash
# Restart the ADB server (clean connection)
adb kill-server
adb start-server

# List connected devices
adb devices
```
