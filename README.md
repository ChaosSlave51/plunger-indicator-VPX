# Plunger Indicator for VPX 10.9

See how far you've pulled back the plunger before you take a skill shot. A slim cyan bar fills as you draw back your analog plunger and empties on release. The three marks show quarter, half, and three-quarter travel. The plugin reads VPX's calibrated plunger input and works across tables without script edits.

![VPX's bundled example table with the cyan plunger meter on the lower right, filled to 65 percent](docs/plunger-indicator.png)

*The meter shown at 65% pull on VPX's bundled example table. The bar is enlarged for the screenshot.*

[**Download Plunger Indicator for Windows x64**](https://github.com/ChaosSlave51/plunger-indicator-VPX/releases/latest/download/PlungerIndicator-Windows-x64.zip)

## Install

Use Visual Pinball X 10.9 for Windows x64 in windowed or borderless fullscreen mode. Map an analog plunger axis in VPX's Input settings for live travel. A keyboard or launch button supplies no analog travel. The meter appears on the Windows playfield window.

1. Close VPX and extract the ZIP.
2. Copy the `PlungerIndicator` folder into `%APPDATA%\VPinballX\10.9\plugins`. If you use a custom VPX preferences folder, copy it into that folder's `plugins` directory. Keep `plugin.cfg` and `plugin-plungerindicator64.dll` together.
3. Start a table and enable the plugin under **F12 → Plugins → Plunger Indicator**. Restart the table if prompted. To enable it from the active `VPinballX.ini` while VPX is closed, use the following setting.

   ```ini
   [Plugin.PlungerIndicator]
   Enable = 1
   ```

## Adjust the meter

Open **F12 → Plugins → Plunger Indicator** to change the horizontal position, vertical position, or bar length. X increases to the right and Y increases down the screen. Bar length is a percentage of the playfield window's shorter edge. The default is X 96%, Y 88%, and length 11%.

Turn on **Preview position** to hold the meter at 65% while you place it. Turn preview off to resume the live reading. Use **Save changes → Save Globally** to keep your settings for all tables, or **Save as Table Override** to apply them to the current table.

## Other VPX plugins

- Bring the Stern Fire or Action Button lamp back into view when your camera crops out the lockdown bar. [LockbarButton for VPX](https://github.com/ChaosSlave51/Lockbar-button-VPX)
- Put a rules card or reference image on the playfield and save its placement per table. [CheatSheet for VPX](https://github.com/ChaosSlave51/CheatSheet-VPX)

## Build from source

From an x64 Visual Studio Developer Command Prompt with the Windows SDK installed, run `src\build.cmd`. Copy `src\build\plugin-plungerindicator64.dll` and `src\plugin.cfg` into the `PlungerIndicator` plugin folder to install the build.

The source is licensed under [GPL-3.0-or-later](LICENSE). See the [VPX plugin SDK attribution](src/sdk/VPX-SDK-LICENSE.txt).
