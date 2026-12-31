# Efficiency, gradients and range

Wayline uses **road speed and outside air temperature** to estimate energy per mile. A cold pack can matter too. The separate cell-temperature view compares drives at similar speed and outside temperature. Battery heating, cabin heating and cooling already affect the power measured at the pack. Wayline cannot isolate the battery heater from a general auxiliary-load reading.

## Reading the charts

- **Contours, 3D surface and Curves** start with estimated efficiency for all 418 cells. A useful estimate is possible before the first journey. The standard unit is miles per kWh. Higher values mean more distance for the same energy.
- **Training** shows the distance actually sampled in each band. Turn to select outside temperature. Jog Down to select speed instead. White is your selection. The mint cross follows the car with fresh readings between 5 and 100 mph. There are 19 speed columns, normally 5 mph apart, and 22 temperature rows, normally 2 °C apart. The two outer rows group the coldest and hottest readings.
- The three percentages show what contributes to the selected estimate. **This cell** comes from measurements made in that band. **Nearby cells** lend information from similar conditions. **i3 estimate** is what remains of the starting model. These weights are not a confidence interval. A long, hilly commute can produce plenty of miles and still be a poor guide to another road.
- **Cells** compares the raw battery-temperature groups. Raw efficiency needs at least five miles in the relevant bin and positive net energy. A cell can have a model estimate while this comparison is still blank. A trip that has so far recovered more energy than it used shows net kWh on the instruments.

## Estimated slope

Install an [r2 regional ZIP](Maps.md) and grant **Files** and **Car data**. Check **OPTION → Map files → Elevation**. The road network file is optional for this readout.

On **Journey** and the **Drive map** without a destination, the arrow gives the direction of the incline. The first number is the angle in degrees. The second is the gradient in percent. A rise of five metres per 100 horizontal metres gives **+2.9° and +5.0%**. Driving back gives negative values. The same estimate appears under the live marker on **Efficiency → Training**. Selecting another speed or temperature changes the cell details only.

Wayline uses recent BMW positions to find the direction of travel. It fits a line through five points in the terrain grid from 80 metres behind to 80 metres ahead. The angle is the arctangent of rise divided by horizontal distance. It smooths successive values and treats gradients below 0.3% as level. A stop, speed below 8 km/h, a stale fix, an uncertain direction, a sharp heading change or inadequate terrain coverage can hide the estimate.

This is an estimate of the local surface. It is independent of the camera tilt and cannot measure the actual pitch of the car. Bends, embankments, wooded roads, buildings, tunnels and bridges can give a misleading slope. The raw GPS altitude alone does not drive the angle display.

## How a journey teaches Wayline

In **Efficiency → OPTION → Learn and save**, turn learning on or off. The [background service](Drive.md#background-collection-and-sharing) can learn while minimised or with Android Auto in front. It needs Manager’s Service, Car data and Diagnostics permissions, background collection enabled, an awake car and fresh signals. Maps add grade information when Files is granted. Learning does not require phone sharing.

1. **Record observed totals.** Integrate pack power and road speed over fresh intervals. Separate recovery from consumption. Skip gaps over 5.5 seconds, invalid signals, implausible temperature jumps and speeds outside the learning range. Display interpolation never creates miles or energy.
2. **Correct for changes in speed and height.** Compare measured and expected energy over short, non-overlapping windows, usually 9–18 seconds. Account for the change in kinetic energy between the start and end speeds and gravitational energy between the two heights. Map heights take priority. If unavailable, the service can use a fresh BMW altitude if the car supplies it. Switching height sources breaks the height comparison for that window.
3. **Weight the observation.** A height correction needs at least 85 metres of travel, a change of at least 3 metres and a plausible grade. Without enough height information the sample gets less weight. Large speed changes, hard braking and unusually high or low energy use reduce influence. Very short or inconsistent windows contribute no fitted correction. The raw distance and energy remain available independently.
4. **Blend what is known.** The model learns the ratio between corrected energy and expected energy per mile. Nearby temperatures up to 6 °C away receive progressively less weight. Adjacent speed bands can contribute less than matching-speed observations. The starting model carries the weight of eight effective miles. Neighbours together contribute at most eight. Direct observations accumulate up to 180 effective miles per cell, after which new observations gradually replace old ones. Borrowing does not add any miles to the Training chart.
5. **Condition on pack temperature when justified.** A correction needs comparable battery temperature groups at the same speed and outside air, with at least 20 miles per group and a reference band. Its effect is limited. Wind, rain, tyre pressure, payload, mechanical braking and heat demand still introduce uncertainty.

The starting [model](../src/drive_model.hpp) assumes 1,500 kg with occupants, 4% rotational allowance, rolling coefficient 0.0115 before temperature adjustment, drag coefficient 0.29, frontal area 2.38 m², 87% drive efficiency and 65% recovery of available braking work. It estimates auxiliary load from air temperature and includes a bounded allowance for low-speed use. These are initial assumptions for the i3. They have not been calibrated to a particular vehicle or measured in this release on the road.

## Offline route forecasts

Install the matching WLG for local directions. The head unit uses the planned time and distance between manoeuvres, with interpolation between adjacent road speeds and temperatures. Waiting at a light does not change the planned pace of the rest of the trip. If outside temperature is unavailable it uses a mild-weather baseline of 17 °C.

When terrain coverage is available, the car samples the route about every 150 metres, with a maximum of 8,192 intervals. At least 80% of the intervals need plausible heights. The calculation uses the **road shape**, independently of the straight-line slope on the free map. A climb adds potential energy. A descent first reduces the power needed at the wheels. Only the surplus can be recovered, subject to conversion losses and the battery’s capacity. The estimate tracks the lowest predicted charge on the way, as well as the arrival percentage.

While the profile is loading, or on stretches without valid heights, the estimate falls back to level terrain. Wayline uses a current energy profile from the phone as supplied and applies no second weather or elevation correction. The native learning grid stays on iDrive. Installing a map on Android does not transfer the car’s learning file or change Android’s online route model.

## Storage and verification

The service saves aggregate observations and fitted values in `climate.bin` after the first complete interval, about once a minute thereafter, and on an orderly stop. It can checkpoint sooner when many bands change. The file has no route trace. Keep app data on same-publisher upgrades. Earlier profiles are read without inventing fine-grained samples. **Clear learning** removes the profile after confirmation.

Run `make test-core` for synthetic elevations, training, profile migration and a supplied phone forecast. With the UK ZIP extracted and matched road network installed in `build/pack`, `make test-height` also compares both directions on a public road in the Peak District. The tests exercise the maths and the software. Keep a reserve and check the car’s instruments.
