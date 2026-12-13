#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITPRO)/libnx/switch_rules

ROOTDIR				?=	$(shell dirname $(realpath $(firstword $(MAKEFILE_LIST))))

GIT_BRANCH			:=	$(strip $(shell git rev-parse --abbrev-ref HEAD 2>/dev/null))
GIT_COMMIT			:=	$(strip $(shell git rev-parse --short HEAD 2>/dev/null))

ifeq (,$(GIT_BRANCH))
GIT_BRANCH			:=	release
endif

ifeq (,$(GIT_COMMIT))
GIT_COMMIT			:=	unknown
endif

GIT_REV				:=	$(GIT_BRANCH)-$(GIT_COMMIT)

ifneq (,$(strip $(shell git status --porcelain 2>/dev/null)))
GIT_REV				:=	$(GIT_REV)-dirty
endif

VERSION_MAJOR		:=	1
VERSION_MINOR		:=	0
VERSION_MICRO		:=	0

APP_TITLE			:=	NXExtract
APP_AUTHOR			:=	zKinqJustin
APP_VERSION			:=	$(VERSION_MAJOR).$(VERSION_MINOR).$(VERSION_MICRO)

BUILD_TIMESTAMP		:=	$(strip $(shell date --utc '+%Y-%m-%d %T UTC'))

TARGET				:=	$(APP_TITLE)
BUILD				:=	build
SOURCES				:=	source \
						source/core \
						source/core/devoptab \
						source/core/devoptab/fatfs \
						source/utils \
						source/app \
						source/storage \
						source/titles \
						source/dump \
						source/ui/theme \
						source/ui/components \
						source/ui/screens
DATA				:=	data
ICON				:=	romfs/icon/$(APP_TITLE).jpg
INCLUDES			:=	include
ROMFS				:=	romfs

BOREALIS_PATH		:=	libs/borealis
BOREALIS_RESOURCES	:=	romfs:/

NXTC_PATH			:=	$(ROOTDIR)/libs/libnxtc

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH		:=	-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

CFLAGS		:=	-g -Wall -Werror -O2 -flto -ffunction-sections $(ARCH) $(DEFINES) $(INCLUDE) -D__SWITCH__
CFLAGS		+=	-DVERSION_MAJOR=$(VERSION_MAJOR) -DVERSION_MINOR=$(VERSION_MINOR) -DVERSION_MICRO=$(VERSION_MICRO)
CFLAGS		+=	-DAPP_TITLE="\"$(APP_TITLE)\"" -DAPP_AUTHOR="\"$(APP_AUTHOR)\"" -DAPP_VERSION="\"$(APP_VERSION)\""
CFLAGS		+=	-DGIT_BRANCH="\"$(GIT_BRANCH)\"" -DGIT_COMMIT="\"$(GIT_COMMIT)\"" -DGIT_REV="\"$(GIT_REV)\""
CFLAGS		+=	-DBUILD_TIMESTAMP="\"$(BUILD_TIMESTAMP)\"" -DBOREALIS_RESOURCES="\"$(BOREALIS_RESOURCES)\"" -D_GNU_SOURCE
CFLAGS		+=	-fmacro-prefix-map=$(ROOTDIR)=

CXXFLAGS	:=	$(CFLAGS) -std=c++20
CFLAGS		+=	-std=c23

ASFLAGS		:=	-g $(ARCH)
LDFLAGS		:=	-specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS		:=	-lmbedtls -lmbedx509 -lmbedcrypto -ljson-c -lz -lnxtc -lnx

LIBDIRS		:=	$(PORTLIBS) $(LIBNX) $(NXTC_PATH)

include $(ROOTDIR)/$(BOREALIS_PATH)/library/borealis.mk

#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SRC	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES		:=	$(OFILES_BIN) $(OFILES_SRC)
export HFILES_BIN	:=	$(addsuffix .h,$(subst .,_,$(BINFILES)))

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export APP_ICON := $(TOPDIR)/$(ICON)

ifeq ($(strip $(NO_ICON)),)
	export NROFLAGS += --icon=$(APP_ICON)
endif

ifeq ($(strip $(NO_NACP)),)
	export NROFLAGS += --nacp=$(CURDIR)/$(TARGET).nacp
endif

ifneq ($(ROMFS),)
	export NROFLAGS += --romfsdir=$(CURDIR)/$(ROMFS)
endif

.PHONY: $(BUILD) all clean clean_all nxtc

all: $(BUILD)

$(BUILD): nxtc
	@[ -d $@ ] || mkdir -p $@
	@MSYS2_ARG_CONV_EXCL="-D;$(MSYS2_ARG_CONV_EXCL)" $(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

nxtc:
	@$(MAKE) --no-print-directory -C $(NXTC_PATH) release

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).nacp $(TARGET).elf

clean_all: clean
	@$(MAKE) --no-print-directory -C $(NXTC_PATH) clean

#---------------------------------------------------------------------------------
else
.PHONY:	all

DEPENDS	:=	$(OFILES:.o=.d)

all	:	$(OUTPUT).nro

$(OUTPUT).nro	:	$(OUTPUT).elf $(OUTPUT).nacp

$(OUTPUT).elf	:	$(OFILES)

$(OFILES_SRC)	:	$(HFILES_BIN)

%.bin.o	%_bin.h :	%.bin
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
