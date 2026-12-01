# iH-asu2026C-EE202-SparkySolar
An Arduino sketch (built with PlatformIO in VS Code) designed to act as a portable wattmeter for testing solar cells (that specifically output 7V/15mA max). Features a scrolling display, independent updates with customizable delays, optional heartbeat LED, and choice of serial monitor-formatting style for use with telemetry plugins.

This sketch has many places for improvement, but it's time to put this one to bed for now. :) Still pretty proud of what's been done with it.

Most questions can be answered by reading through the heavily-annotated code. I'm loathe to do a write-up here because it'd just be repeating myself... buuut since I already did:
>  * config header:
>    * initialize with a ton of constants and variables used elsewhere in the program (for pin assignments, resistor values, update delays, etc)
>    * prototype helper functions & a setup function
>  * setup: pinModes, Serial Monitor & LCD begin, initialize the ticker's fields (count size of fields, etc, store for use with that function) and finish with a splash screen
>  * main: (three instructions, lol) Check if it's time to get updates, and if so, do it. Have the heartbeat and scrollticker functions check themselves.
>    * doUpdate: if it's time, pull pin values and recalculate everything. set an "updated" flag for the heartbeat & scrollticker to see. trigger the serial monitor.
>      * setField: updates the ticker string's values (in prep for the LCD ticker update)
>      * doSM: prints each variable (in a modular way, using constants defined by an #ifdef at beginning of config header)
>    * heartbeat: (uses Arduino's built-in LED on pin13) if it's on, check if it's time to turn off. if "updated" flag is on, turn the LED on.
>    * handleLCD: if update has happened or if it's time to scroll, update the variables and call drawTicker. Finally turns the "updated" flag back off.
>      * drawTicker: does what it says.
> I'm probably forgetting something, but again, check the code for more.

NOTE: This is a heavily-modified version of a final lab assignment for a class. If you happen to be doing that lab right now... feel free to use this code as inspiration, but don't cheat! :)
