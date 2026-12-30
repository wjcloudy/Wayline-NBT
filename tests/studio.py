"""Exercise the model actually selected by Vehicle and the iDrive inspector."""
from pathlib import Path
from tempfile import TemporaryDirectory

from window import run


def change_model(dial, save=True):
    # OPTION from the 3D viewer focuses Vehicle model.
    dial.push(2048)
    dial.push(8)
    dial.push()
    dial.turn(1)
    dial.push(1 if save else 4)
    dial.push(4)


def check_tailgate(frame):
    """Surface, low lamps and contact shadow at the 270° camera."""
    # Use several pixels of the prismatic lens so a single specular edge
    # cannot mask a change in the glass material or lamp state.
    grey = frame.convert("L")

    def bright(box):
        return sorted(grey.crop(box).tobytes())[-12]

    for x in (316, 514):
        upper = bright((x-10, 210, x+10, 226))
        lower = bright((x-10, 302, x+10, 318))
        assert 75 < upper < lower-10, ("Glass lens vs bumper", upper, lower)
        guide = frame.crop((x-12, 232, x+12, 248))
        rgb = guide.convert("RGB").tobytes()
        assert sum(r > 182 and g < 104 and b < 104 for r, g, b in zip(rgb[::3], rgb[1::3], rgb[2::3])) >= 35
    assert grey.crop((379, 316, 451, 329)).getextrema()[1] < 64, "Rear plate is not blank black"
    assert grey.getpixel((415, 432)) + 8 < grey.getpixel((180, 432)), "Missing floor shadow"


def compact_preferences():
    # A live-mode restart exercises the car's preferences with temporary
    # storage. No actual car, live data or pre-seeded settings are required.
    with TemporaryDirectory() as temp:
        folder = Path(temp)

        def sample(dial, name=None):
            frame = dial.shot(name, page=0, delay=.82)
            return frame.crop((251, 201, 391, 329)).tobytes()

        with run(folder, "--compact", demo=False) as dial:
            standard = sample(dial, "compact-i3")
            change_model(dial, save=False)
            assert sample(dial) == standard, "Cancelled model change was applied"
            change_model(dial)
            sport = sample(dial, "compact-i3s")
            assert sport != standard, "No i3s in compact layout"
        with run(folder, "--compact", demo=False) as dial:
            assert sample(dial) == sport, "Saved i3s did not survive restart"
            change_model(dial)
            assert sample(dial) == standard, "Could not revert to standard i3"
    print("PASS compact i3 and i3s, cancel, save, restart and restore")


def main():
    profiles = []
    for sport in (False, True):
        with TemporaryDirectory() as temp:
            folder = Path(temp)
            variant = "i3s" if sport else "i3"
            with run(folder, "--lane") as dial:
                dial.choose(4, 0)
                if sport:
                    # Demo mode deliberately ignores the car's preferences.
                    change_model(dial)

                def capture(label):
                    return dial.shot(variant + "-" + label, page=0, delay=.85)

                first = capture("vehicle")
                # Two independent regions at 1440 × 540. The far lamp is
                # smaller in perspective, but its U must still be readable.
                for box, minimum in (((124, 240, 153, 283), 23), ((285, 244, 368, 285), 135)):
                    area = first.crop(box).convert("L")
                    assert sum(area.histogram()[230:]) > minimum, (variant, box)
                region = (235, 242, 571, 366)

                def paint(image):
                    return image.crop(region).tobytes()

                dial.push(2048)
                front = capture("inspector")
                assert paint(first) == paint(front), "Vehicle and 54 degree camera disagree"
                dial.turn(-3)
                side = capture("side")
                assert paint(side) != paint(front), "Dial did not reach profile"
                profiles.append(side.crop((128, 295, 213, 403)).tobytes())
                dial.turn(-5)
                rear = capture("tailgate")
                check_tailgate(rear)
                dial.turn(2)
                assert paint(capture("rear")) != paint(rear), "Rear orbit stuck"
                dial.turn(6)
                assert paint(capture("return")) == paint(front), "Rotary return lost alignment"
                dial.push()
                battery = capture("battery")
                assert paint(battery) != paint(front), "Battery reveal failed"
                dial.push()
                wheel = capture("wheel")
                dial.turn(1)
                assert paint(capture("next-wheel")) != paint(wheel), "Wheel selector stuck"
                dial.push(4)
                assert paint(capture("back")) == paint(first), "BACK changed the vehicle pose"
                dial.push(256)
                assert paint(capture("profile")) == paint(side), "Shortcut and rotary profile disagree"
    assert profiles[0] != profiles[1], "Both settings used the same model"
    print("PASS i3 and i3s lights, matching 54 degree views, rotary and direct profile, battery, wheels and BACK")
    compact_preferences()


if __name__ == "__main__":
    main()
