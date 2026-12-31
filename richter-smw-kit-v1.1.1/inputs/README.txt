Place your own legally obtained game files in this folder:

  1. SotN (USA) Track 1 disc image  -  the single-track .bin with raw 2352-byte
     sectors (538,655,040 bytes; SHA-256
     ce01203a9df93e001b88ef4c350889c19f11ffba89d20f214bdd8dec0b2d8d7c).
     .cue/.chd/multi-track images are not supported directly.

  2. Super Mario World (USA) ROM  -  .sfc (524,288 bytes unheadered) or .smc
     (524,800 bytes with the 512-byte copier header, which setup strips).
     SHA-1 of the unheadered ROM must be
     6b47bb75d16514b6a476aa0c73a683a2a4c18765.

Put exactly one .bin and one ROM here, then run setup from the kit root
(the parent of this folder):
  Windows:  ..\setup.cmd
  Linux:    ../setup.sh

Or pass explicit paths from the kit root:
  Windows:  setup.cmd --disc PATH --rom PATH
  Linux:    ./setup.sh --disc PATH --rom PATH

These files are yours. Do not share this folder, ../work/ or ../run/ - they
contain game-derived data.
