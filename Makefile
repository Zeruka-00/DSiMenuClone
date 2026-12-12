TARGET   := DSiMenuClone
BUILD    := build
SOURCES  := .
INCLUDES :=
DATA     :=
GRAPHICS :=
ROMFS    :=
LIBS     := -lcitro2d -lcitro3d -lctru -lm

export DEVKITPRO ?= /opt/devkitpro
export DEVKITARM ?= $(DEVKITPRO)/devkitARM

include $(DEVKITARM)/3ds_rules

# 兜底目标，防止 include 失败时 make 报 "No targets"
.PHONY: all
all: $(TARGET).3dsx
