import sys,re
p=sys.argv[1]; s=open(p).read(); new=[l.rstrip() for l in sys.stdin if "address =" in l]
m=re.search(r"\nfunctions = \[\n(.*?)\]\n", s, re.S)
have=dict((int(a,16),l) for l in m.group(1).splitlines() for a in re.findall(r"address = 0x([0-9A-Fa-f]+)",l))
for l in new:
    a=int(re.search(r"address = 0x([0-9A-Fa-f]+)",l).group(1),16); have[a]="    "+l.strip()
body="".join(have[a]+"\n" for a in sorted(have))
s=s[:m.start()]+"\nfunctions = [\n"+body+"]\n"+s[m.end():]
open(p,"w").write(s); print(f"  functions: {len(have)}")
