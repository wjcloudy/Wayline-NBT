"""Route-free GPS projection and rotary input on the SDK's full and split surfaces."""
from pathlib import Path
import shutil, struct, tempfile, time, zlib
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
        report(3,47,-1.25831)
        # On both renderers, a single GPS event must give more than a
        # single jump, away from the instrument and the animated heading.
        crop=(65,228,234,300) if flags else (86,245,312,340)
        samples=set()
        for _ in range(8):
            samples.add(d.shot(page=2,delay=.105).crop(crop).tobytes())
        assert len(samples)>=3,(prefix,len(samples))
        print("PASS",prefix,len(samples),"distinct map frames on one position update")
        d.push()
        north=d.shot(prefix+'-north',2,.8)
        # In each case the perspective origin stays near the bottom of the
        # map. Only the bearing marker changes from a dot to a pointer.
        split=bool(flags)
        box=(257,297,353,377) if split else (352,367,471,465)
        assert waiting.crop(box).tobytes()!=arrow.crop(box).tobytes()
        assert arrow.crop(box).tobytes()!=north.crop(box).tobytes()
        report(4,44,-1.25806)
        d.push()
        d.push(8);d.push();d.turn(1);d.push();d.push(4)
        car=d.shot(prefix+'-car',2,1.1)
        assert car.crop(box).tobytes()!=arrow.crop(box).tobytes()
        d.push(2048);d.shot(page=9)
        d.push(4);d.shot(page=2)
        d.push(64);d.push();d.turn(2);d.push()
        d.shot(prefix+'-moving-entry',9)
        print('PASS',prefix,'free 3D, direction, north up, vehicle, NAV and moving postcode entry',flush=True)

def grade(folder,flags):
    prefix='split-slope' if flags else 'wide-slope'
    # Artificial 4 m eastward steps around the public Oxford replay point.
    # With 40 columns per tile, the slope is about +4.65% in this direction.
    for name in ('uk.wlv','uk.wlc'):
        shutil.copyfile(Path('assets/replay') / name, folder / name)
    tile=struct.pack('<BBh',40,1,19)+bytes(4*x for y in range(60) for x in range(40))
    entry=struct.pack('<IIII',764*7200+3574,1064,len(tile),zlib.crc32(tile))
    (folder/'uk.wlh').write_bytes(struct.pack('<8sIIII',b'WLUKH002',20261227,1,
        zlib.crc32(entry),1064+len(tile))+bytes(1024)+entry+tile)
    (folder/'nbt-bridge1-cds-sensors.temperatureExterior').write_text('1 {"temperatureExterior":9.5}\n')
    # A pre-upgrade learning profile with multiple observed bands. Exercise a
    # loaded training screen as well as the empty and simulated starts.
    profile=bytearray(176*(32+22*19))
    total=0.
    for i in range(22):
        for j in range(19):
            miles=max(0.,(12.-abs(10-i)*1.3)*(11.-abs(7-j)*1.2))
            if i>=20 or j>15 or i<2:miles=0.
            total+=miles
            struct.pack_into('<dd',profile,32*176+16*(i*19+j),miles,miles*(.19+.0006*j*j))
    struct.pack_into('<dd',profile,0,total,total*.25)
    (folder/'climate.bin').write_bytes(struct.pack('<8sI',b'WLCLIM03',zlib.crc32(profile))+profile)
    with run(folder,*flags,demo=False,files=folder) as d:
        def update(n,speed=54):
            d.report(folder,'driving.speedActual',speed,n)
            d.report(folder,'navigation.GPSPosition','{"latitude":51.75102,"longitude":%.6f}'%(-1.259+n*.000145),n)
        def light(image,box):
            if flags:
                box=tuple(int((v-(890 if v>880 else 8))*.75+(612 if v>880 else 0)) if i%2==0
                          else int(75+(v-75)*.75) for i,v in enumerate(box))
            return sum(cnt for cnt,(r,g,b) in image.crop(box).getcolors(50000) if min(r,g,b)>196)
        gauge=(42,106,303,177)
        update(1)
        d.push(128)
        d.shot(page=2,delay=.75)
        update(2)
        moving=d.shot(prefix,2,.81)
        assert light(moving,gauge)>130,prefix
        d.push()
        update(3)
        assert light(d.shot(prefix+'-north',2,.7),gauge)>130
        update(4,0)
        assert light(d.shot(prefix+'-stopped',2,.69),gauge)<60
        d.choose(4,3)
        d.push(2048)
        for n in (5,6,7):
            update(n)
            time.sleep(.52)
        assert light(d.shot(prefix+'-drive',15,.28),gauge)>130
        d.choose(3,11)
        for n in (8,9,10):
            d.push()
            update(n)
            time.sleep(.57)
        current=d.shot(prefix+'-training',8,.31)
        angle=(1145,492,1260,528)
        assert light(current,angle)>50,prefix
        d.report(folder,'driving.speedActual',54,11)
        expired=d.shot(prefix+'-expired',8,2.35)
        assert light(expired,angle)<20,prefix
        print('PASS',prefix,'incline in 3D, north-up, Drive and Training, hidden after stop or GPS loss')

def main():
    for flags in [(),('--compact','--ember')]:
        with tempfile.TemporaryDirectory() as tmp:
            grade(Path(tmp),flags)
    for cpu in [False,True]:
        for flags in [(),('--compact',)]:
            with tempfile.TemporaryDirectory() as tmp:
                drive(Path(tmp),flags,cpu)
if __name__=='__main__':main()
