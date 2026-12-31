"""Optional cross-check of i3 recorded replies from OBDb. No car connection."""
from pathlib import Path
import sys,re,urllib.request
root=Path('build')
ref='f66b9ba173501dc2b8848ceb20def162463bbee2'
fields=['HVBAT_SOC','HVBAT_V','HVBAT_C','HVBAT_CT_MIN HVBAT_CT_MAX',
        'HVBAT_CELL_V_MIN HVBAT_CELL_V_MAX']+[
        f'TP_{w} TT_{w} TP_SET_{w} TPMS_BAT_{w}' for w in ['FL','FR','RL','RR']]+[
        'RANGE_E_CUR AUX_PWR',None,None,'EM_RPM EM_TQ EM_TQ_TGT','EM_T_1 EM_T_2',
        'INV_T_U INV_T_V INV_T_W DCDC_T_BOARD','OBC_KL30_V OBC_AC_V_1 OBC_AC_V_2 OBC_AC_V_3','HVBAT_SOH','VSS']
commands=['DDBC','DD68','DD69','DDC0','DDBF','DC98','DC99','DC9A','DC9B','D111',
          None,None,'DEA7','DEA6','DE8C','DE86','6335','D107']
with (root/'replies.txt').open('w') as out:
    for i,did in enumerate(commands):
        if not did:continue
        ecu='07' if i<5 or i==16 else '29' if i<9 else '60' if i in (9,17) else '15' if i==15 else '1A'
        path=root/(did+'.yaml')
        if not path.exists():
            link=f'https://raw.githubusercontent.com/OBDb/BMW-i3/{ref}/tests/test_cases/2021/commands/6F1.6{ecu}.22{did}%7Ce={ecu},fc=1.yaml'
            path.write_bytes(urllib.request.urlopen(link,timeout=20).read())
        for part in path.read_text().split('- expected_values:')[1:]:
            expect,reply=part.split('response:')
            data=[float(re.search('I3_'+k+r':\s*([-.\d]+)',expect).group(1)) for k in fields[i].split()]
            frames=re.findall('6'+ecu+r'F1([0-9A-F]+)',reply)
            head=frames[0]
            if head.startswith('0'):
                msg=head[2:][:int(head[:2],16)*2]
            else:
                assert head.startswith('10')
                msg=(head[4:]+''.join(x[2:] for x in frames[1:]))[:2*int(head[2:4],16)]
            print(i,msg,*data,*([data[-1]]*(4-len(data))),file=out)
