#---------------------------------------------------------------------------------
# Quadropus Rampage -- Nintendo Switch wrapper (32-bit / AArch32, GameMaker runner)
#
# Ships NO game code and NO game assets: the game's own APK (the player's copy,
# any name) is read at run time, and its libraries are unpacked from it on the
# first launch.
#
# The build is the android32 runtime's (runtime/runtime.mk: devkitARM +
# libnx32 + mesa32 from portlibs32/); ./build.sh runs it in the toolchain
# container. Output: quadropusrampage_nx.nsp, which the launcher NRO carries
# (launcher/).
#---------------------------------------------------------------------------------
TARGET               := quadropusrampage_nx
PORT_NPDM_PROGRAM_ID := 0x01000000000010F7
PORT_NPDM_VERSION    := 0.1.0
include runtime/runtime.mk

# The picture in the bars, built in by .incbin (source/qr_art_data.S)
$(BUILD)/qr_art_data.o: art/sides.rgba
