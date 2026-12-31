# Wayline settings

Open **MENU → Settings** on iDrive. Turn to highlight a row. The right panel shows its current value and what pressing will do. For a list or number, press, turn to choose, then press to confirm. **BACK** or **Left** cancels an edit. Some switches change with one press. Check the prompt before confirming a reset or starting phone sharing.

![Settings on iDrive](screens/settings.png)

## Readings and privacy

| In Wayline | What it changes |
| --- | --- |
| **Car readings** | With Car data and Diagnostics permission in Manager, readings start when fresh speed data arrives. Switch off to remember that choice. Local readings work without a phone. |
| **Data status** | Shows how recently the car reported each reading. Opening this row leaves permissions alone. On a setup without the normal road sensors, **Backup charge %** appears here instead. Compare the backup value against the dashboard at several charge levels before confirming it. |
| **Power updates** | Normal, Faster and Live change how often Wayline requests pack power. The car and the bridge determine the actual [refresh rate](Compatibility.md#refresh-and-speed-sources). |
| **Learn and save** | Records efficiency on iDrive using speed, battery power and outside air temperature. The Training view shows the [sample distance and model weights](Efficiency.md). |
| **Clear learning** | Clears the full speed and temperature history. Press again while parked to confirm, or press BACK to keep it. |
| **Send car data** | Turn this on to share battery and tyre readings with **all** paired phones that have Companion access. There’s no time limit. Turn this off or end the service to stop sharing. Minimising the screen can leave the service running. |
| **Speed display** | BMW display uses the indicated speed when the car provides it. Road speed uses the measured speed. Both fall back to a fresh road reading. This setting only changes the dial. |

For the phone display, [pair Wayline Auto separately](../README.md) even if NBT Manager is paired. Then open **Car link → Car readings → Read from iDrive** on the phone. Phone permissions, routing and file transfer are separate choices.

## Navigation and charging

| In Wayline | What it changes |
| --- | --- |
| **Arrival reserve** | Charge you want left at your destination, from 0 to 100%. A trip sent from the phone can supply its own reserve. |
| **Charge target** | Percentage used to estimate charging time, from 5 to 100%. It cannot stop a charge or change BMW settings. |
| **Stored routes** | Choose Latest to use the newest phone route, or select a saved trip. A route may bring its own charge target. |
| **Map files** | Reload transferred files and check the region, date, elevation layer and coverage. See [maps and storage](Maps.md) for the separate offline routing file. |
| **Map marker** | Choose the default arrow or your selected car in Journey and lane guidance. |
| **Spoken turns** | Plays Wayline's own route instructions on iDrive when Sound is allowed. Off by default. Phone navigation has its own voice settings. |
| **Charging price** | Set pence per kWh added to the battery, up to 200. Zero hides the cost. This estimate excludes charging losses and session fees. |
| **Speed on chart** | Chooses the reference speed on Efficiency while parked. The 19 bands start at 5–9 mph and end at 95–100 mph. |
| **Tyre pressure** | Show all four readings in bar or psi. |

## Pages and appearance

| In Wayline | What it changes |
| --- | --- |
| **Start page** | Open Vehicle, Journey, Battery, Charging, Music, All pages or Drive when Wayline starts. Hiding Music removes it from the choices. |
| **Auto switching** | Only switches between Drive and Charging after charging starts or you move off. Other pages stay where you left them. |
| **Music** | Show or hide the Music page and MEDIA shortcut. Hiding them leaves audio playing. |
| **Screen layout** | Automatic fits the available display. Left 2/3 leaves the right side free for the BMW widget. |
| **Vehicle model** | Select BMW i3 or i3s for the illustrations and optional map marker. |
| **Instruments** | Select A1 Road or A4 Panorama. In Drive, jog Down to switch layout directly. Jog Right to swap instruments and the map. |
| **Highlight style** | Change the selected row to Glacier, Prism, Halo or Clear. |
| **Button finish** | Change the labelled MENU, NAV and OPTION symbols to Sapphire, Lens, Crystal or Clear. |
| **Control icons** | Choose Frost or Clear ring for the controller prompts. |
| **Colour theme** | Choose Ice blue or Ember for Wayline menus, instruments and maps. The BMW volume bar keeps its own colour. A [projection app can draw a separate volume display](https://github.com/JayJay3071/nbt-android-auto/blob/main/docs/DECODER.md#volume-popup) over Android Auto. |
| **How to use** | Press to advance through the tips. BACK returns to Settings. |

## NBT Manager overrides

In NBT Manager, open Wayline's app settings. Where available, choose **app** to let Wayline remember your choice. If a row in Wayline says Manager controls it, change the corresponding option here.

| Manager option | Choices |
| --- | --- |
| Start page | `app`, `car`, `drive`, `map`, `charge` or `menu` |
| When reopened | `resume` returns to the last page. `start-page` opens your chosen start page. |
| Background car readings | `on` permits collection while minimised, including under Android Auto, while Manager keeps the service alive. `off` pauses background collection. |
| Drive or Charging | `app`, `on` or `off` overrides Auto switching. |
| Music tab | `app`, `on` or `off` controls the page and shortcut. |
| Route source | `auto` tries the phone first and falls back to an installed offline road network. `phone` requires the paired phone. `offline` requires the matching road file. |

**Updates.** Update the existing app in place and keep its files. Appearance, startup and power preferences are saved in `cockpit.bin`. Wayline reads older supported formats. Clearing app data removes saved choices. A new route may change trip values, and phone sharing needs fresh consent after the service stops.

## Simulator

The demo has its own controls. **Route** uses London to Oxford. Change **Arrival reserve**, **Playback speed** (1×, 10× or 30×) or **Scenario** (Motorway, Winter, DC charging or Signal lost). **Restart demo** starts again. **Map marker**, **Vehicle model**, **Instruments**, **Colour theme**, **Control icons** and **How to use** let you try the display without enabling real car readings.
