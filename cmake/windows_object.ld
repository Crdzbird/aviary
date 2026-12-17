/* Links the Windows engine into one ordinary COFF object for the static
   archive. Compilers give every function and constant its own section, which
   is more than that format holds, and sections marked to be merged by name
   could be replaced by another library's copy in the final program. One
   section per kind solves both, with the code in four because a section can
   have 65535 relocations at most. The unwind table is not called .pdata: ld
   sorts a section of that name by address, which here are not known yet, and
   exceptions would find the wrong function. The second $ in the name of the
   thread variables sorts them before .tls$ZZZ, the end of the memory Windows
   gives each thread. .drectve only aligned C common symbols, which
   get storage in .bss here. */
OUTPUT_FORMAT(pe-x86-64)
SECTIONS
{
  .text$a : { *(.text$_*) }
  .text$b : { *(.text$[a-m]*) }
  .text$c : { *(.text$[n-z]*) }
  .text$d : { *(.text .text.* .text$*) }
  .data : { *(.data .data.* .data$*) }
  .rdata : { *(.rdata .rdata.* .rdata$* .rodata .rodata.*) }
  .pdata$aviary : { *(.pdata .pdata.* .pdata$*) }
  .xdata : { *(.xdata .xdata.* .xdata$*) }
  .tls$$aviary : { *(.tls .tls$*) }
  .bss : { *(.bss .bss.* .bss$*) *(COMMON) }
  .ctors : { *(.ctors .ctors.*) }
  .dtors : { *(.dtors .dtors.*) }
  /DISCARD/ : { *(.drectve) *(.debug* .debug$*) *(.comment) *(.note*) }
}
