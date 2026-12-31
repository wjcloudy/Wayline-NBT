"""Route-free GPS projection and rotary input on the SDK's full and split surfaces."""
from pathlib import Path
import shutil, tempfile, time
from window import run

def drive(folder, flags, cpu):
    prefix=('split' if flags else 'wide')+'-free-'+('cpu' if cpu else 'gles')
    # A clean checkout has a regional replay pack. Keep its example route out
    # of this route-free run and never overwrite a developer's full map.
    for name in ('uk.wlv','uk.wlc','gb.wlx'):
        shutil.copyfile(Path('assets/replay') / name, folder / name)
    with run(folder,*flags,demo=False,cpu=cpu,files=folder) as d:
        def report(seq,kph,longitude):
            d.report(folder,'driving.speedActual',kph,seq)
            d.report(folder,'sensors.temperatureExterior',9.5,seq)
            d.report(folder,'driving.displayRangeElectricVehicle',123,seq)
            d.report(folder,'navigation.GPSPosition','{"latitude":51.75102,"longitude":%.6f}'%longitude,seq)
        report(1,0,-1.25883)
        d.push(128)
        waiting=d.shot(prefix+'-still',2,1.4)
        report(2,47,-1.25856)
        arrow=d.shot(prefix,2,1.4)
        d.push()
        north=d.shot(prefix+'-north',2,.8)
        # In each case the perspective origin stays near the bottom of the
        # map. Only the bearing marker changes from a dot to a pointer.
        split=bool(flags)
        box=(257,297,353,377) if split else (352,367,471,465)
        assert waiting.crop(box).tobytes()!=arrow.crop(box).tobytes()
        assert arrow.crop(box).tobytes()!=north.crop(box).tobytes()
        report(3,44,-1.25831)
        d.push()
        d.push(8);d.push();d.turn(1);d.push();d.push(4)
        car=d.shot(prefix+'-car',2,1.1)
        assert car.crop(box).tobytes()!=arrow.crop(box).tobytes()
        d.push(2048);d.shot(page=9)
        d.push(4);d.shot(page=2)
        d.push(64);d.push();d.turn(2);d.push()
        d.shot(prefix+'-moving-entry',9)
        print('PASS',prefix,'free 3D, direction, north up, vehicle, NAV and moving postcode entry',flush=True)

def main():
    for cpu in [False,True]:
        for flags in [(),('--compact',)]:
            with tempfile.TemporaryDirectory() as tmp:
                drive(Path(tmp),flags,cpu)
if __name__=='__main__':main()
