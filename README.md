# PopGo Control (V2)

An unofficial Windows tool for the Acer PopGo mouse. It is not made or supported by Acer. It has not yet been tested on Windows.

## What it does

- Shows whether you are using 2.4 GHz / USB or Bluetooth
- Estimates your DPI from a movement test
- Shows the report rate (Hz), with the peak for each mode
- Saves a separate Windows cursor speed for each mode
- Imitates the feel of a chosen DPI
- Remaps mouse buttons and the wheel

## What it cannot do

- **It cannot change or directly read the mouse's real DPI.** Use the DPI button on the mouse to change it.
- It cannot remap the DPI button.

## How to start

1. Close any older PopGo app.
2. Run `PopGoControlV2.exe`. Nothing needs installing.
3. The app is unsigned, so Windows SmartScreen may warn you. If you trust the file, click **More info**, then **Run anyway**.
4. Move the mouse. The top right shows the active mode.

## DPI test

1. Place a ruler on your desk.
2. Press **F8** (or **Fn+F8** on some laptops).
3. Slide the mouse exactly 10 cm to the right in a straight line.
4. Press **F8** again.

Repeat in the other mode. Run it again whenever you press the DPI button.

## DPI feel and cursor speed

- After the test, click a DPI number. The app picks the closest Windows cursor speed.
- You can also click the speed bars to set it yourself.
- Very high or low targets may not be reachable.
- Games that use raw input ignore this setting.
- Turning off **Enhance pointer precision** in Windows gives a closer match.

## Button remapping

- Click a row to cycle through the actions.
- Supported: left, right, middle, back, forward, wheel up and wheel down.
- **Press F9 to reset all buttons.**
- Remaps work only while the app is open.
- They also affect your touchpad and other mice.
- They may not work in apps run as administrator. Some games may reject them.

## Settings and closing

- Settings are saved in `PopGoControlV2.ini`, next to the app.
- Closing the app normally restores the cursor speed you had when you opened it.

## Troubleshooting

| Problem | What to try |
|---|---|
| No mode shown | Move the mouse; check the "Device" line at the bottom |
| Clicking a DPI number does nothing | Run the F8 test in that mode first |
| F8 or F9 does not work | Try with Fn, or close other apps using that key |
| Cursor speed stayed changed after a crash | Reset it in Windows mouse settings |
