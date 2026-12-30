"""Regression samples on the optional UK car graph. Synthetic queries only."""
from pathlib import Path
import os,re,subprocess

graph=Path(os.environ.get("WAYLINE_GRAPH","build/pack/uk.wlg"))
def probe(a,b):
    return subprocess.run(['build/probe',str(graph),*map(str,a),*map(str,b)],text=True,capture_output=True,timeout=45)

cases=[
    ("Rutland", (52.6704,-.7307), (52.5885,-.7225), 9.7,11),
    ("Acton to Oxford", (51.509122,-.261426), (51.751980,-1.257621), 80,100),
    ("London to Edinburgh", (51.5041,-.0865), (55.9523,-3.1953), 590,750),
    ("Luton to Oxford", (51.88069,-.42469), (51.75548,-1.258948), 66,94),
    ("Oxford to Luton", (51.75093,-1.25884), (51.88437,-.40758), 66,94),
    ("Birmingham to Manchester", (52.48234,-1.88632), (53.47742,-2.23669), 118,160),
    ("Belfast to Derry", (54.595,-5.9339), (54.991,-7.319), 100,145),
    ("Cardiff to Swansea", (51.4814,-3.1794), (51.6206,-3.943), 55,90),
    ("Inverness to Fort William", (57.478,-4.2247), (56.8205,-5.1046), 95,125),
    ("Exeter to Plymouth", (50.7219,-3.53195), (50.3714,-4.1434), 60,90),
]
for i,(name,a,b,low,high) in enumerate(cases):
    result=probe(a,b)
    assert result.returncode==0,(name,result.stdout,result.stderr)
    summary,details,*turns=result.stdout.splitlines()
    match=re.search(r"\(([\d.]+)/([\d.]+)m snap\) (\d+)m in (\d+)s, (\d+) points, (\d+) turns",details)
    assert match,details
    origin,end,length,seconds,count,n=map(float,match.groups())
    assert origin<=65 and end<=120 and low<length/1000<high,details
    assert 100<count<=50000 and 1<n<=1500 and len(turns)==n and seconds>0
    metres=[int(t.strip().split('m')[0]) for t in turns]
    assert metres==sorted(metres) and metres[-1]==length and 'Turn around' not in result.stdout
    if i==0:
        # The route must not turn around the A47 splitter to save a few seconds.
        assert any('Take exit 2' in t and 'A6003' in t for t in turns)
        assert not any('Sharp right' in t and 'A47' in t for t in turns)
    if i==1:
        assert any('Keep left' in t and 'M40' in t for t in turns)
    if end>=25:
        assert 'm to pin' in turns[-1],turns[-1]
    print('PASS',name,details.split(' (')[1],summary.rsplit(', ',1)[-1])
for a,b,error in [
    ((0,0),cases[1][2],"No road near GPS fix"),
    (cases[1][1],(0,0),"Check the entrance"),
    (cases[6][1],cases[7][2],"No connecting road"),  # no scheduled ferries
]:
    result=probe(a,b)
    assert result.returncode==1 and error in result.stdout,(result.stdout,result.stderr)
print('PASS distant points, no unverified road link across the sea')
