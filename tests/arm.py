"""Tests de l'ELF produit par nwlink. Seuls les 5 appels EADK sont simules."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_PC,
                               UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_C1_C0_2)

BASE, RAM = 0x90000000, 0x20000000
KEY = dict(zip("0123456789", [48,42,43,44,36,37,38,30,31,32]))
KEY.update(dict(zip("!BHLUDRV+-/E", [4,5,6,0,1,2,3,15,45,46,40,52])))
with Path("output/Geo3DTerm.elf").open("rb") as file:
    elf = ELFFile(file)
    symbols = {sym.name: sym["st_value"] & ~1 for sym in elf.get_section_by_name(".symtab").iter_symbols()}
    sections = [(s["sh_addr"], s.data()) for s in elf.iter_sections()
                if s["sh_flags"] & 2 and s["sh_type"] != "SHT_NOBITS"]
    static = elf.get_section_by_name(".bss")["sh_addr"] + elf.get_section_by_name(".bss")["sh_size"] - RAM

def run(keys):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    cpu.mem_map(BASE, 0x20000)
    cpu.mem_map(RAM, 65536)
    for addr, data in sections:
        cpu.mem_write(addr, data)
    cpu.mem_write(RAM+static, b"\xA5"*(65536-static))
    cpu.reg_write(UC_ARM_REG_C1_C0_2, 0xf << 20)
    cpu.reg_write(UC_ARM_REG_SP, RAM+65536)
    stop = BASE+0x1f000
    cpu.reg_write(UC_ARM_REG_LR, stop | 1)
    events = [0]
    for letter in keys + "H":
        events += [1 << KEY[letter], 0]
    events = iter(events)
    log = []
    strips = []
    def hook(uc, address, size, name):
        a,b = uc.reg_read(UC_ARM_REG_R0),uc.reg_read(UC_ARM_REG_R1)
        if name == "eadk_keyboard_scan":
            key = next(events, None)
            assert key is not None, (keys, log[-12:])
            uc.reg_write(UC_ARM_REG_R0, key & 0xffffffff)
            uc.reg_write(UC_ARM_REG_R1, key >> 32)
        elif name == "eadk_display_draw_string":
            x,y = b & 65535,b >> 16
            msg = bytes(uc.mem_read(a, 80)).split(b"\0")[0].decode("ascii")
            assert x+7*len(msg)<=320 and y+14<=240, (x,y,msg)
            log.append(msg)
        elif name.startswith("eadk_display_push_rect"):
            x,y,w,h = a & 65535,a >> 16,b & 65535,b >> 16
            assert w and h and x+w<=320 and y+h<=240, (x,y,w,h)
            if name=="eadk_display_push_rect":
                buf=uc.mem_read(uc.reg_read(UC_ARM_REG_R2), w*h*2)
                strips.append(bytes(buf))
        uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
    for name in ("eadk_keyboard_scan","eadk_display_draw_string","eadk_display_push_rect",
                 "eadk_display_push_rect_uniform","eadk_timing_msleep"):
        cpu.hook_add(UC_HOOK_CODE,hook,name,begin=symbols[name],end=symbols[name])
    cpu.emu_start(symbols["main"]|1, stop, count=120000000)
    assert cpu.reg_read(UC_ARM_REG_PC)==stop, (keys,log[-10:])
    free=bytes(cpu.mem_read(RAM+static,65536-static))
    peak=65536-(len(free)-len(free.lstrip(b"\xA5")))
    return "\n".join(log),strips,peak

def fields(*objects):
    return "".join(str(v)+"!" for obj in objects for v in obj)

O=(0,0,0)
X,Y,Z=(1,0,0),(0,1,0),(0,0,1)
L=O+X
P,Q,R=X+(-1,),Y+(-2,),Z+(-3,)
cases=[
 ("11",[O,(2,2,2)],"AB = 2*sqrt(3)"),
 ("12",[X,Y],"Somme = (1; 1; 0)"),
 ("13",[X,Z,("-1/2",),(3,)],"Somme = (-1/2; 0; 3)"),
 ("14",[("2/5",)*3],"2*sqrt(3)/5"),
 ("15",[X,(-2,0,0)],"k = -2"),
 ("16",[O,X,Y],"ne sont pas alignes"),
 ("17",[X,Y,(2,3,0)],"a = 2 et b = 3"),
 ("18",[O,X,Y,(1,1,0)],"Coplanaires (det nul)"),
 ("19",[Z,X,Y,(1,2,3)],"(3; 1; 2)"),
 ("21",[X,(1,1,0)],"45,000 deg"),
 ("22",[X,Y],"n = u x v = (0; 0; 1)"),
 ("23",[O,X,Y],"n est normal"),
 ("24",[L,Z+Y],"Non secantes"),
 ("25",[L,P],"Colineaires"),
 ("26",[P,Q],"Produit nul"),
 ("31",[X,Y],"x = 1 - 1*t"),
 ("32",[O,X],"x = 0 + 1*t"),
 ("33",[("-3/2",0,0),L],"M est sur la droite"),
 ("34",[("1/2",0,0),("1/3",0,0)],"2x - 1 = 0"),
 ("35",[X,Y,Z],"x + y + z - 1 = 0"),
 ("36",[Z,X,Y],"z - 1 = 0"),
 ("37",[X,P],"appartient au plan"),
 ("41",[L,(2,3,0)+Y],"s = -3"),
 ("42",[L,P],"I = A + t*u = (1; 0; 0)"),
 ("43",[P,Q],"z = t"),
 ("44",[P,Q,R],"I = (1; 2; 3)"),
 ("51",[Z,P],"H = (1; 0; 1)"),
 ("52",[Y,L],"H = (0; 0; 0)"),
 ("53",[P,(-2,0,0,6)],"Distance MH = 2"),
 ("61",[X,("3/2",)],"= 9/4"),
 ("62",[O,X],"Rayon = 1/2"),
 ("63",[O,X,Y],"Aire ABC = 1/2"),
 ("64",[O,X,Y,Z],"|det|/6 = 1/6"),
 ("41",[L,L],"Droites confondues"),
 ("41",[L,Y+X],"strictement paralleles"),
 ("41",[L,Z+Y],"non coplanaires"),
 ("42",[L,Q],"strictement parallele"),
 ("42",[L,Y+(0,)],"incluse"),
 ("43",[P,P],"Plans confondus"),
 ("43",[P,X+(0,)],"strictement paralleles"),
 ("44",[P,Q,P],"Droite d'intersection"),
 ("44",[R,R,R],"Plan commun"),
 ("44",[P,Q,X+(0,)],"Intersection vide"),
 ("21",[O,X],"angle non defini"),
 ("31",[X,X],"droite non unique"),
 ("35",[O,X,(2,0,0)],"Pas de plan unique"),
 ("64",[O,O,X,Y],"Volume = 0"),
 ("17",[X,X,Y],"hors de Vect"),
 ("19",[X,X,Y,Y],"pas une base"),
 ("61",[O,(-2,)],"rayon doit etre"),
 ("14",[(4000000000,0,0)],"Capacite 64 bits"),
]
if __name__=="__main__":
    high=0
    for code,objects,expected in cases:
        log,_,peak=run(code+fields(*objects)+"RR")
        assert expected in log.replace("\n"," ") and "OK Stocker" in log,(code,expected,log[-550:])
        high=max(high,peak)
    print(len(cases),"scenarios de calcul ARM valides")
    log,strips,peak=run("51"+fields(Z,P)+"+LRUD+-!B!11BBBB7B11V1!0!0!0E")
    assert "Projete H" in log and "Rappeler depuis la banque" in log and "AB = sqrt(2)" in log, log[-1200:]
    assert len(strips)>=16*9 and len(set(strips))>30
    log,_,_=run("14"+"1/0!")
    assert "denominateur nul" in log
    print("Banque, erreurs, clavier, rendu et rotation OK.",len(strips),"bandes RGB565")
    print("RAM statique",static,"octets. Maximum observe avec pile",max(peak,high),"octets.")
