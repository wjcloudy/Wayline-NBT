"""Exercise actual host windows, Foundry controller wire and both renderers."""
from contextlib import contextmanager
from pathlib import Path
import os, select, signal, socket, struct, subprocess as sp, tempfile, time
from PIL import ImageGrab, ImageChops, ImageStat

BLUE=(105,214,255)
PREVIEWS=Path(os.environ.get('WAYLINE_PREVIEWS','previews'))
PREVIEWS.mkdir(exist_ok=True)


class Driver:
    def __init__(self, proc, dial, width, ready):
        self.proc,self.dial,self.w,self.ready=proc,dial,width,ready
        self.seq=self.rotation=0
    def turn(self, delta=0, button=0):
        self.seq+=1
        self.rotation+=delta
        self.dial.send(struct.pack("<4BIIi",67,1,1,0,self.seq,button,self.rotation))
        if button:self.turn()
        time.sleep(.055)
    def push(self, mask=1):
        self.turn(0,mask)
    def choose(self, start, end):
        """Press MENU for the directory, jump columns, then turn and open."""
        self.push(2)
        cols=(end//4-start//4)%4
        for _ in range(cols):self.push(2048)
        if end%4!=start%4:self.turn(end%4-start%4)
        self.push()
    def key(self,k):
        sp.check_call(["xdotool","key",k])
        time.sleep(.08)
    def shot(self,name=None,page=None,delay=.34):
        time.sleep(delay)
        assert self.proc.poll() is None
        image=ImageGrab.grab(xdisplay=os.environ["DISPLAY"]).crop((0,0,self.w,540))
        if name:image.save(PREVIEWS/(name+".png"))
        assert image.getcolors(250) is None
        if page is not None:
            tab=(0,2,2,3,3,3,0,2,3,2,0,4,5,5,5,1)[page]
            x=(196+79*tab if self.w==960 else 254+131*tab)
            assert image.getpixel((x,67)) in (BLUE,(255,164,99)),(name,page,image.getpixel((x,67)))
        return image
    def report(self,directory,name,value,seq=1):
        f=directory/("nbt-bridge1-cds-"+name)
        f.write_text('%d {"%s":%s}\n'%(seq,name.split('.')[1],value))


@contextmanager
def run(folder,*flags,demo=True,check=False,cpu=False,files=None,diag=None,settings=None,most=None):
    a,b=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
    r,w=os.pipe()
    with tempfile.TemporaryFile() as lease:
        env=dict(os.environ,NBT_LAUNCH="check" if check else "user",NBT_DATA_DIR=str(folder),
                 WAYLINE_DEMO="1" if demo else "0",NBT_CDS_DIR=str(folder),WAYLINE_DESKTOP_PREFS=str(folder),
                 NBT_CONTROLLER_FD=str(b.fileno()),NBT_BRIDGE_CAPS="controller,show,files,car-data")
        env.pop("NBT_FILES_DIR",None)
        if files is not None:env["NBT_FILES_DIR"]=str(files)
        if settings:
            env["NBT_BRIDGE_CAPS"]+=",live-settings"
            env["NBT_SETTINGS_FILE"]=str(settings)
        if cpu:env["WAYLINE_CPU_MAP"]="1"
        fds=(b.fileno(),w,lease.fileno())
        env.pop("NBT_MOST_FD",None)
        if most is not None:
            fds+=(most.fileno(),)
            env["NBT_BRIDGE_CAPS"]+=",most"
            env["NBT_MOST_FD"]=str(most.fileno())
        env.pop("NBT_DIAG_FD",None)
        if diag is not None:
            fds+=(diag.fileno(),)
            env["NBT_BRIDGE_CAPS"]+=",diag"
            env["NBT_DIAG_FD"]=str(diag.fileno())
        proc=sp.Popen(["./build/wayline","--ready-fd",str(w),"--lease-fd",str(lease.fileno()),*flags],
                      pass_fds=fds,env=env)
    os.close(w);b.close()
    try:
        assert select.select([r],[],[],10)[0] and os.read(r,1)==b"R"
        drive=Driver(proc,a,960 if "--compact" in flags else 1440,r)
        if not check:
            wid=sp.check_output(["xdotool","search","--sync","--name","Wayline"],timeout=8).splitlines()[0]
            sp.check_call(["xdotool","windowfocus",wid])
            drive.turn()
            time.sleep(.45)
        yield drive
        if check:proc.terminate()
        elif proc.poll() is None:
            drive.push(2)
            try:proc.wait(.25)  # A second MENU exits from the directory.
            except sp.TimeoutExpired:drive.push(2)
        assert proc.wait(6)==0
    finally:
        if proc.poll() is None:proc.kill();proc.wait()
        a.close();os.close(r)


def compare(gpu,cpu,box):
    difference=ImageStat.Stat(ImageChops.difference(gpu.crop(box),cpu.crop(box)))
    error=sum(difference.mean)/3
    print("GLES / software mean absolute difference %.3f of 255"%error)
    assert error<2.0


def seamless(image):
    # The full layout has a one-pixel divider. The compact surface is
    # resampled and has no divider. Check the actual composited surfaces.
    compact=image.width==960
    side,edge=(611,612) if compact else (879,881)
    def delta(a,b):
        return max(abs(i-j) for i,j in zip(image.getpixel(a),image.getpixel(b)))
    right=max(delta((side,y),(edge,y)) for y in range(116,412))
    top=max(delta((x,74),(x,75)) for x in range(10,side-120))
    assert right<=3 and top<=(9 if compact else 3),(image.width,right,top)
    print("PASS map edge fades",image.width,"right",right,"top",top)


def window_changes(folder,cycles=4):
    """Exercise one living SDK viewer, including its absolute controller counter."""
    with run(folder,"--lane") as d:
        wid=sp.check_output(["xdotool","search","--sync","--name","Wayline"],timeout=6).splitlines()[0]
        screen=d.shot(page=2)
        proc=Path("/proc")/str(d.proc.pid)
        # Suspend between OPTION down and up. The turn and push in iDrive
        # belong to iDrive. A long hold must not open Wayline's control guide.
        d.seq+=1
        d.dial.send(struct.pack("<4BIIi",67,1,1,0,d.seq,8,d.rotation))
        time.sleep(.12)
        d.proc.send_signal(signal.SIGSTOP)
        try:
            time.sleep(.7)
            # More than one SDK read. No action at the end of the queue
            # should get through when the first batch is discarded.
            for _ in range(73):
                d.seq+=1
                d.rotation+=1
                d.dial.send(struct.pack("<4BIIi",67,1,1,0,d.seq,0,d.rotation))
            d.push(2)
            while select.select([d.ready],[],[],0)[0]:
                assert os.read(d.ready,4096)
            d.proc.send_signal(signal.SIGUSR1)
        finally:
            d.proc.send_signal(signal.SIGCONT)
        assert select.select([d.ready],[],[],2.8)[0] and b"R" in os.read(d.ready,4096)
        returned=d.shot(page=2)
        assert screen.crop((0,0,820,70)).tobytes()==returned.crop((0,0,820,70)).tobytes()
        d.push(8);d.shot(page=12);d.push(4);d.shot(page=2)
        # Resizing in place must refresh both the GL viewport and UI layout.
        sizes=[]
        for _ in range(cycles):
            for width in (960,1440):
                sp.run(["xdotool","windowsize","--sync",wid,str(width),"540"],timeout=4,
                       check=True,stderr=sp.PIPE)
                d.w=width
                frame=d.shot(page=2,delay=.30)
                assert frame.crop((width-30,110,width-5,380)).getbbox()
            sizes.append((len(list((proc/"fd").iterdir())),len(list((proc/"task").iterdir())),
                          int((proc/"status").read_text().split("VmRSS:")[1].split()[0])))
        assert sizes[-1][0]<=sizes[0][0]+2 and sizes[-1][1]<=sizes[0][1]+2,sizes
        print("PASS pause, SHOW, controller rearm and %d live width changes. FDs, threads and resident KiB"%(
            cycles*2),sizes[0],sizes[-1])


def test(folder):
    with run(folder,demo=False,check=True):
        print("PASS lifecycle check")
    window_changes(folder)
    with run(folder,"--lane") as d:
        # New installs start on the arrow. A saved car selection still wins.
        first=d.shot("lanes",2,.73)
        seamless(first)
        d.push(8);d.push();d.turn(1);d.push();d.push(4)
        lane=d.shot("lanes-i3",2,.73)
        d.push(8);d.push();d.turn(1)
        d.shot("marker-demo",12)
        d.push();d.push(4)
        arrow=d.shot("arrow",2,.66)
        compare(first,arrow,(365,350,469,470))
        for box in [(355,351,470,464),(1000,350,1106,435)]:
            assert arrow.crop(box).tobytes()!=lane.crop(box).tobytes()
        assert arrow.crop((30,105,532,233)).tobytes()==lane.crop((30,105,532,233)).tobytes()
        d.push(8);d.push();d.turn(-1);d.push(4);d.push(4)
        assert d.shot(delay=.4).crop((355,351,470,464)).tobytes()==arrow.crop((355,351,470,464)).tobytes()
        d.push()
        north=d.shot("north-up",2,.68)
        north.save(PREVIEWS/"arrow-north.png")
        d.push(8);d.push();d.turn(-1);d.push();d.push(4)
        top=d.shot("north-up-i3",2,.66)
        assert north.crop((350,210,484,429)).tobytes()!=top.crop((350,210,484,429)).tobytes()
        assert lane.crop((30,240,740,465)).tobytes()!=top.crop((30,240,740,465)).tobytes()
        d.push()
        d.push(8);d.push();d.turn(1);d.push();d.push(4)
        d.key("r");d.key("space")
        d.shot("journey",2,.85)
        d.turn(1);d.shot("journey-zoom",2,.58);d.turn(-1)
        d.choose(4,5);d.shot("overview",1,.83)
        d.choose(5,0)
        d.shot("vehicle",0)
        d.push(512);d.shot("side",0,.71)
        d.push();d.shot("tyres",6)
        d.push(512);d.shot("tyres-psi",6)
        d.choose(1,7);d.shot("chargers",7)
        d.push(512);d.shot("nearby",7)
        d.choose(7,11);d.shot("efficiency",8)
        d.choose(11,2);d.shot("cabin",10)
        d.push();d.shot("cabin-access",10,.65)
        d.push(4);d.push(2048);d.shot("drive",15,.78)
        d.push(2048);d.shot("drive-energy",15,.76)
        d.push();d.shot("trip",15)
        d.push(4);d.shot(page=15,delay=.68)
        d.key("l");d.choose(4,8)
        d.shot("battery",3)
        d.turn(1);d.push();d.key("space");d.shot("charging",4)
        d.choose(9,10);d.key("r");d.key("space");d.shot("plan",5)
        d.push(8);d.shot("options",12)
        d.push(4);d.key("Tab");d.shot("winter",5)
        d.key("Tab");d.key("Tab");d.push(128);d.shot("offline",2)
        d.key("Tab");d.shot("recovered",2,.65)
        assert select.select([d.ready],[],[],2)[0] and b"R" in os.read(d.ready,100)
        print("PASS wide replay, camera toggle, charging, all car views, efficiency, cabin, energy plan, winter and signal loss")
    with run(folder,"--lane",cpu=True) as d:
        compare(arrow,d.shot(delay=.78),(0,75,815,540))
    with run(folder,"--lane","--compact") as d:
        small=d.shot("compact-lanes",2,.72)
        seamless(small)
        d.choose(4,0);d.push(512);d.shot("compact-side",0,.71)
        d.choose(0,9);d.shot("compact-charging",4)
        d.push(64);d.push();d.turn(-13);d.push();d.turn(9);d.push()
        d.shot("compact-dial",9)
    with run(folder,"--lane","--compact",cpu=True) as d:
        compare(small,d.shot(delay=.75),(0,75,612,423))
    with run(folder,"--lane","--compact") as d:
        d.push(8);d.push();d.turn(-1);d.push();d.push(4)
        compact=d.shot("compact-lanes-i3",2,.68)
        small.save(PREVIEWS/"compact-arrow.png")
        assert compact.crop((249,278,368,410)).tobytes()!=small.crop((249,278,368,410)).tobytes()
        d.push()
        plan=d.shot("compact-north-up-i3",2,.75)
        assert plan.crop((55,160,565,360)).tobytes()!=compact.crop((55,160,565,360)).tobytes()
        assert plan.crop((635,141,939,355)).tobytes()==compact.crop((635,141,939,355)).tobytes()
        d.push()
        compare(compact,d.shot(delay=.75),(0,75,612,423))
        d.push(8);d.push();d.turn(1);d.push();d.push(4)
    with run(folder,"--lane") as d:
        again=d.shot(delay=.7)
        compare(arrow,again,(365,350,469,470))
        print("PASS arrow, car, lane graphic, map preview, cancel, compact, saved desktop preference")
    # The prior profile still needs a check that its unverified SOC is inert.
    with run(folder,"--legacy-cds",demo=False,files=folder) as d:
        missing=d.shot("waiting",0)
        for name,value in [("driving.displayRangeElectricVehicle",163),("sensors.temperatureExterior",7.5),
                ("sensors.SOCBatteryHybrid",74.2),("sensors.temperatureInterior",21.0),("driving.odometer",48019)]:
            d.report(folder,name,value)
        live=d.shot("reported",0,.9)
        for box in ((905,170,1315,300),(1190,320,1320,370),(1165,12,1295,60),(1150,419,1340,467),(602,444,795,510)):
            assert live.crop(box).tobytes()!=missing.crop(box).tobytes(),box
        d.report(folder,"sensors.SOCBatteryHybrid",255,2)
        invalid=d.shot("partial",0,.91)
        box=(1190,320,1320,370)
        assert invalid.crop(box).tobytes()==missing.crop(box).tobytes()
        d.push(128);d.shot("no-route",2)
        for expected in (1,9,7,2):
            d.push(128);d.shot(page=expected,delay=.44)
        d.push(4);d.shot(page=0,delay=.5)
        for expected in (9,7,2,1,9):
            d.push(64);d.shot(page=expected,delay=.44)
        d.push(128);d.shot(page=2,delay=.45)
        print("PASS physical MAP and NAV cycle all four pages, BACK returns to Vehicle")
        d.push();d.shot(page=9)
        d.push(8);d.shot("settings",12)
        d.report(folder,"sensors.SOCBatteryHybrid",74.2,3)
        d.report(folder,"driving.speedActual",0)
        d.turn(14)  # Car readings to Verify CDS via the new Spoken turns row.
        before=d.shot(page=12,delay=.85)
        d.push();confirm=d.shot("verify-cds",12)
        # Confirming a battery source must not arm Clear learning above it.
        row=(550,183,772,245)
        assert before.crop(row).tobytes()==confirm.crop(row).tobytes()
        d.push()
        assert (folder/"settings.bin").read_bytes()[7]&16
        d.push()
        assert not (folder/"settings.bin").read_bytes()[7]&16
        print("PASS dial confirmation and revocation for BMW CDS")
        d.turn(12);d.shot("guide",12)  # Verify CDS to Control guide, past icons and theme.
        d.push();d.push();d.shot("guide-dial",12)
        d.push();d.push();d.shot("credits",12)
        d.turn(1);d.turn(7);d.push();d.turn(-1);d.shot("map-marker",12)
        d.push();d.push(4)
        pref=(folder/"settings.bin").read_bytes()
        assert not pref[7]&8
        d.push(8)
        d.turn(6);d.push();d.turn(1);d.push(4);d.push(4)
        assert not ((folder/"settings.bin").read_bytes()[7]&2)
        d.push(8);d.turn(6);d.push();d.turn(1);d.push();d.push(4)
        reserved=d.shot("reserved")
        assert reserved.crop((960,0,1440,540)).getbbox() is None
        print("PASS car channel, sentinel rejected, empty map to Places, real settings and reserved right third")
    with run(folder,demo=False,files=folder) as d:
        assert d.shot().crop((960,0,1440,540)).getbbox() is None
        d.push(128);d.push(8);d.push();d.turn(1);d.push()
        assert (folder/"settings.bin").read_bytes()[7]&8
        print("PASS display and marker preferences restored after relaunch")


if __name__=="__main__":
    with tempfile.TemporaryDirectory() as folder:test(Path(folder))
