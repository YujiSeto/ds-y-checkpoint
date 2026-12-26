# DS Y Checkpoint — BlocksDS Makefile
export BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core
export BLOCKSDSEXT ?= /opt/wonderful/thirdparty/blocksds/external

NAME		:= DSYCheckpoint
GAME_TITLE	:= DS Y Checkpoint
GAME_SUBTITLE	:= Save Manager & Editor
GAME_AUTHOR	:= YujiSeto
GAME_ICON	:= icon.bmp

SOURCEDIRS	:= source
INCLUDEDIRS	:= source

CXXFLAGS	:= -std=gnu++17 -O2 -Wall -Wextra -Wno-unused-parameter

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
