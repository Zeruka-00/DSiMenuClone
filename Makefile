TARGET   := DSiMenuClone
BUILD    := build
SOURCES  := .
INCLUDES :=
DATA     :=
GRAPHICS :=
ROMFS    :=

LIBS     := -lcitro2d -lcitro3d -lctru -lm

#---------------------------------------------------------------------------------
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>devkitPro")
endif

include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# 关键：告诉链接器去哪找 libctru / libcitro2d / libcitro3d
#---------------------------------------------------------------------------------
LIBPATHS := -L$(DEVKITPRO)/libctru/lib
INCLUDE  := -I$(DEVKITPRO)/libctru/include
export LIBPATHS
export INCLUDE
