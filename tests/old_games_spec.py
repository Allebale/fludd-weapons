import re,os,subprocess,glob
# one spec file a version: every table's size, each member's place, and the main table's pointers
for d in sorted(glob.glob('*/sms_mod.h')):
    n=os.path.dirname(d); s=open(d).read(); t=re.sub(r'/\*.*?\*/','',s,flags=re.S); t=re.sub(r'//[^\n]*','',t)
    c='#include <stddef.h>\n#include <stdio.h>\n#include "%s/sms_mod.h"\nint main(){\n'%n
    tabs={}
    for m in re.finditer(r'(?:typedef )?struct (\w+) \{(.*?)\n\}[ \w]*;',t,re.S):
        S,b=m.group(1),m.group(2)
        if S=='SmsApi':
            c+='printf("API %zu %d %d\\n",sizeof(SmsApi),SMS_MOD_API_MAJOR,SMS_MOD_API_MINOR);\n'
            for T,x in re.findall(r'const struct (\w+)\s*\*\s*(\w+);',b)+re.findall(r'const (\w+)\s*\*\s*(\w+);',b):
                if T!='struct': c+='printf("PTR %s %s %%zu\\n",offsetof(struct SmsApi,%s));\n'%(T,x,x)
        elif S.endswith('Api'):
            c+='printf("TAB %s %%zu\\n",sizeof(struct %s));\n'%(S,S)
            for x in re.findall(r'\(\*(\w+)\)\s*\(',b): c+='printf("FN %s %s %%zu\\n",offsetof(struct %s,%s));\n'%(S,x,S,x)
            if re.search(r'uint32_t magic;',b): c+='printf("MAG %s %%zu\\n",offsetof(struct %s,magic));\n'%(S,S)
    for M in re.findall(r'#define (\w+_MAGIC)\b',s): c+='printf("MV %s %%u\\n",(unsigned)%s);\n'%(M,M)
    c+='return 0;}\n'; open('l.c','w').write(c)
    r=subprocess.run('gcc -w l.c -o l -I. && ./l > %s/spec.txt'%n,shell=True,capture_output=True,text=True)
    if r.returncode: print(n,r.stderr[:300])
