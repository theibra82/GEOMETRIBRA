"""Execution des tests C sur Cortex-M emule, sans bibliotheque hote."""
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UcError
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_SP, UC_ARM_REG_C1_C0_2

cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
cpu.mem_map(0x90000000, 0x40000)
cpu.mem_map(0x20000000, 65536)
with open("output/test-arm.elf","rb") as file:
    elf = ELFFile(file)
    for section in elf.iter_sections():
        if section["sh_flags"] & 2 and section["sh_type"] != "SHT_NOBITS":
            cpu.mem_write(section["sh_addr"],section.data())
    entry = elf.header.e_entry
    failure = elf.get_section_by_name(".symtab").get_symbol_by_name("failure_line")[0]["st_value"]
stop = 0x9003f000
cpu.reg_write(UC_ARM_REG_C1_C0_2, 0xf << 20)
cpu.reg_write(UC_ARM_REG_SP, 0x20010000)
cpu.reg_write(UC_ARM_REG_LR, stop | 1)
try:
    cpu.emu_start(entry|1,stop,timeout=90000000)
except UcError:
    print("Ligne de test en erreur",int.from_bytes(cpu.mem_read(failure,4),"little"))
    raise
assert cpu.reg_read(UC_ARM_REG_PC)==stop
print("Tests C valides - fractions, racines, Gauss, projections et scene de 32 objets")
