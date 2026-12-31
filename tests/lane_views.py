"""Run real full and compact replay windows for different lane positions."""
from pathlib import Path
import struct
import tempfile
import zlib
from window import run


def junction(folder, directions, mask, action, label, exit_number=0, right_traffic=False):
    source = Path("assets/replay")
    for name in ("uk.wlv", "gb.wlx", "uk.wlc", "updates.wlf"):
        (folder/name).symlink_to((source/name).resolve(strict=True))
    # Copy the replay envelope and replace only the interchange selected
    # by --lane. The production route and the car's saved data stay intact.
    data = bytearray((source/"route0.wlr").read_bytes())
    count, turns, groups = struct.unpack_from("<IHH", data, 20)
    pos = 43+data[42]+12*count
    for _ in range(turns):
        at, = struct.unpack_from("<I", data, pos)
        if 76000 <= at < 76950:
            data[pos+8:pos+10] = bytes([action | (128 if right_traffic else 0),exit_number])
            start = pos+10
            text = label.encode("ascii")
            data[start:start+1+data[start]] = bytes([len(text)])+text
        pos += 10
        for _ in range(3):
            pos += 1+data[pos]
    found = False
    for _ in range(groups):
        at, n = struct.unpack_from("<IB", data, pos)
        if 76000 <= at < 76950:
            data[pos+4:pos+6+n] = bytes([len(directions) | (128 if right_traffic else 0),mask]+directions)
            found = True
            break
        pos += 6+n
    assert found
    struct.pack_into("<I", data, 8, zlib.crc32(data[12:]))
    (folder/"route0.wlr").write_bytes(data)


def show(name, signs, mask, action, label, compact, exit_number=0, car=True, right_traffic=False):
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        junction(folder, signs, mask, action, label, exit_number, right_traffic)
        with run(folder,"--lane",*(["--compact"] if compact else []),files=folder) as control:
            if car:
                control.push(8)
                control.push()
                control.turn(1)
                control.push()
                control.push(4)
            size = "split" if compact else "full"
            frame = control.shot(size+"-"+name, 2, .86)
            # Probe the body of each lane above the direction glyphs.
            n = len(signs)
            mid = 1122
            for i in range(n):
                width = min(432,n*124)/n*(.43+.71*(226-164)/276)
                x,y = mid+(i+.5-n*.5)*width,226
                if compact:
                    x,y = 612+.75*(x-890),75+.75*(y-75)
                r,g,b = frame.getpixel((round(x),round(y)))[:3]
                assert (g-r>60 and b>85) == bool(mask & (1<<i)), (name,size,i,r,g,b)
            # The white shaft on an outside straight lane must follow
            # the lane's projected centre, even after the compact filter.
            if name == 'straight-right':
                centres = []
                for row in (272, 312):
                    x = mid + 62*(.43+.71*(row-164)/276)
                    y = row
                    if compact:
                        x,y = 612+.75*(x-890),75+.75*(row-75)
                    pixels = []
                    for col in range(round(x)-11,round(x)+12):
                        r,g,b = frame.getpixel((col,round(y)))[:3]
                        if r>145 and g>195 and b>204:
                            pixels.append(col)
                    assert len(pixels)>=4, (size,row,pixels)
                    centre = sum(pixels)/len(pixels)
                    assert abs(centre-x) < 1.3, (size,row,centre,x)
                    centres.append(centre)
                assert centres[1]-centres[0] >= 3.5, (size,centres)
            if action==8:
                scale=.75 if compact else 1.
                x=round((71-(8 if compact else 0))*scale)
                y=round(75+67*scale)
                w=round(12*scale)
                centre=frame.crop((x-w,y-w,x+w+1,y+w+1))
                ink=sum(centre.convert('L').histogram()[169:])
                stem_y=round(75+100*scale)
                stem=sum(frame.getpixel((u,stem_y))[2]>180 for u in range(x-5,x+6))
                assert stem>=round(5*scale),(size,name,stem)
                assert (ink>8)==(0<exit_number<=99), (size,name,ink)
            print('PASS', size, name)
            return frame


if __name__ == "__main__":
    for compact in (False,True):
        show("left-three",[2,3,1],1,2,"Turn left",compact)
        show("right-four",[2,1,5,4],8,5,"Turn right",compact)
        show("straight-eight",[8,2,32,1,1,64,4,16],8,0,"Keep ahead",compact)
        show("uturn",[128,1,4],1,7,"U-turn",compact)
        show("straight-right",[2,1],2,0,"Keep ahead",compact)
        show("slight-left",[32,1,4],1,1,"Bear left",compact,car=False)
        show("slight-right",[2,1,64],4,4,"Bear right",compact,car=False)
        show("sharp-left",[8,1,4],1,3,"Sharp left",compact,car=False)
        show("sharp-right",[2,1,16],4,6,"Sharp right",compact,car=False)
        show("multi",[3,1,5],7,0,"Keep ahead",compact,car=False)
        show("choice",[3,1,5],3,0,"Keep ahead",compact,car=False)
        show("split",[33,1,65],1,1,"Bear left",compact,car=False)
        show("unmarked",[0,1,4],1,0,"Keep ahead",compact,car=False)
        show("five",[2,3,1,5,4],6,0,"Keep ahead",compact,car=False)
        show("six",[8,2,1,1,4,16],12,0,"Keep ahead",compact,car=False)
        show("seven",[8,2,32,1,64,4,16],16,4,"Bear right",compact,car=False)
        # These are separate lane masks in the replay, never derived from the ordinal.
        for number,mask in [(0,3),(1,1),(2,3),(3,2),(4,2),(5,2),(6,2),(12,2)]:
            name="round-"+str(number)
            text="Roundabout, exit "+str(number) if number else "Enter roundabout"
            left=show(name,[3,5],mask,8,text,compact,number,car=False)
            if number==3:
                right=show(name+"-continental",[3,5],mask,8,text,compact,number,car=False,right_traffic=True)
                rect=(8,77,96,168) if compact else (14,80,121,197)
                from PIL import ImageChops
                delta=ImageChops.difference(left.crop(rect),right.crop(rect))
                assert sum(delta.convert("L").histogram()[55:])>50, "Roundabout must change with driving side"
