# Wayline navigation marker

The blue arrow is the default on a fresh installation. In native Wayline open Journey and press OPTION. Press the controller to edit, turn to choose the car or the arrow, then press to save. BACK cancels an edit. The car follows the i3 or i3s model setting. Press the controller on the map to switch between 3D follow and north up.

## Cameras and road markings

* The 3D map uses a rear view rendered with the chase camera. The 2D map turns a separate overhead view around its centre. The perspective view is anchored at the rear tyre contacts. The marker is enlarged for readability and does not represent the car's scale on the map.
* The lane panel uses one camera for each position in a group of two to eight lanes. Both axles point along the selected lane. Every recommended lane is highlighted. The marker sits in the recommended lane nearest the centre of the diagram. This is route guidance. Wayline has no sensor for which lane the driver occupies.
* The native renderer projects the entire curved outline of each direction arrow onto the same plane as the dashed lines. It integrates coverage over eight subpixel rows. Shared turn lanes separate the arrowheads vertically. The compact layout scales both axes equally.
* The 960 × 540 screenshots show the app's area on a narrow display. It can also be selected in Display when Manager supplies the full width. BMW's widget and its visibility flag are outside the app.
* Android Auto uses its own 3D and overhead map views of the i3 and a matching blue marker. The host draws its own lane guidance. The native lane panel appears in Wayline NBT.

Each native model has 37 pre-rendered camera views, packed into the app at build time. Follow the [vehicle studio instructions](../tools/studio/README.md) to regenerate the camera sets. Run `make test-ui` on Linux for the full and compact replay screenshots and controller checks. `tests/lane_views.py` uses temporary junction variants to exercise left, right, combined, U-turn and outside straight lanes.

## Original illustration reference

The first illustrated marker is retained in `assets/i3-nav.png` as a reference. Its generation prompt follows. The current navigation cameras use the owner's 3D model.

> Use case: stylized-concept

> Asset: a single high-quality illustrated car sprite, PNG with genuine alpha transparency, used as the position marker on a dark three-dimensional navigation map. Designed to stay legible when scaled to only 60 pixels wide. New drawing from scratch.

> Subject: a dark midnight-blue 2021 BMW i3 electric city car (I01), heading straight towards the TOP edge of the image, perfectly symmetrical, precisely viewed from ABOVE AND BEHIND on the car centreline. HIGH BIRD'S-EYE REAR VIEW. Camera elevation 60 degrees above the road, looking DOWN at the car from the rear, only 30 degrees away from vertical top-down. Zero yaw, zero roll. Mild perspective, orthographic-like, both sides identical. The car is clearly much longer than it is wide. Most of what we see is the TOP of the car: the small curved nose and short bonnet at the TOP, broad sloping front windscreen, long dark charcoal panoramic roof with a tiny shark fin, blue shoulder rails, side mirrors, rear spoiler and glass hatch. The foreshortened rear end with the two very distinctive bright red U-shaped BMW i3 tail lights in the black hatch and a small plain yellow UK plate faces the BOTTOM. Only narrow hints of tyres. Show enough of the hatch for it to read as an i3, but it takes up only the bottom quarter. Full body, big and centred, all edges and both mirrors inside frame. Portrait format 2:3.

> Style: polished slightly playful flat vector-like automotive illustration for a premium in-car navigation UI. Bold clean forms, cel-shaded, graphic, simplified, crisp edges, clean two or three blue tone planes. Strong cool pale ice-blue rim highlights on the sides and along top edges to separate the blue silhouette from a dark navy map. Midnight-blue bodywork and clear azure blue highlights, simplified dark slate glass with a few broad diagonal reflection shapes. Contrasting bright red U-shaped tail lamps and tiny white-and-blue roundel. No airbrushing. No photo, no realistic reflections, no glare, no rendering noise, no heavy cartoon sticker border. No legible text or registration, no other cars. No road, no map, no UI, no pointer, no coloured circle, no glow on the ground, no shadow, no floor. The entire background must be transparent.
