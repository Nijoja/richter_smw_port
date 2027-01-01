Place your own legally obtained game files in this folder:

  1. Castlevania: Symphony of the Night (USA) disc dump
     Any of these layouts works:
       - the Track 1 data .bin on its own (raw 2352-byte sectors,
         538,655,040 bytes; SHA-256
         ce01203a9df93e001b88ef4c350889c19f11ffba89d20f214bdd8dec0b2d8d7c),
       - or the whole multi-track dump: the .cue plus the Track 1 data .bin
         and any Track 2 audio .bin (as extracted from a disc-dump archive),
       - or a cooked 2048-byte/sector .iso (supported, though raw Track 1
         is what the pinned hash describes).
     Setup finds the data track by its ISO 9660 signature, ignores audio
     tracks, and ignores a PlayStation BIOS (SCPH1001.BIN etc. - NOT needed;
     remove it if you like). A .cue passed with --disc is resolved to its
     Track 01 image.

  2. Super Mario World (USA) SNES ROM
       - .sfc (524,288 bytes) or .smc (524,800 bytes with a 512-byte
         copier header, which setup strips). SHA-1 of the unheadered ROM:
         6b47bb75d16514b6a476aa0c73a683a2a4c18765.
       - This is a Super Nintendo ROM, NOT a PlayStation .cue/.bin disc
         image. If it is inside a .zip/.7z archive, extract it first;
         setup only reads .sfc/.smc files.

Extensions are matched case-insensitively. Setup reports what it selected
and what it ignored. If several ROMs are present, the one matching the
pinned US ROM is chosen; if several disc data images are present, pass
--disc with the .cue or Track 1 .bin.

Run setup from the kit root (the parent of this folder):
  Windows:  ..\setup.cmd
  Linux:    ../setup.sh

Or pass explicit paths from the kit root:
  Windows:  setup.cmd --disc PATH --rom PATH
  Linux:    ./setup.sh --disc PATH --rom PATH
  (--disc accepts a Track 1 .bin or the dump's .cue)

These files are yours. Do not share this folder, ../work/ or ../run/ - they
contain game-derived data.
