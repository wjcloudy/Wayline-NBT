"""Convert one user-supplied delay observation into the Wayline M40 format."""
import argparse
from pathlib import Path
import struct
import time

def encode(start, end, minutes, at):
    a,z=round(start*100),round(end*100)
    if not (0 <= a < z <= 5424 and 1 <= minutes <= 180 and 1700000000 <= at <= 0xffffffff):
        raise ValueError("Check route miles, delay and observation time")
    return struct.pack('<8s4I',b'WLT40V01',at,a,z,minutes)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('start',type=float,help="miles from route start")
    p.add_argument('end',type=float,help="miles from route start")
    p.add_argument('minutes',type=int)
    p.add_argument('--at',type=int,help="actual observation time in Unix seconds, defaults to now")
    args=p.parse_args()
    Path('m40.wltraf').write_bytes(encode(args.start,args.end,args.minutes,
        int(time.time()) if args.at is None else args.at))
