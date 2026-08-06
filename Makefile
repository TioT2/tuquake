#
# Quake Makefile for Linux 2.0
#
# Aug '98 by Zoid <zoid@idsoftware.com>
#
# ELF only
#

BASEVERSION=1.09
VERSION=$(BASEVERSION)

ARCH=$(shell uname -m)

BUILD_DIR=build
BUILD_DEBUG_DIR=$(BUILD_DIR)/debug
BUILD_RELEASE_DIR=$(BUILD_DIR)/release

CC=clang

BASE_CFLAGS=-std=c23 -Wno-trigraphs -MMD
RELEASE_CFLAGS=$(BASE_CFLAGS) -O3
DEBUG_CFLAGS=$(BASE_CFLAGS) -g -fsanitize=address -fsanitize=leak -fno-omit-frame-pointer -fno-optimize-sibling-calls

MESA_DIR=/usr/local/src/Mesa-2.6

LDFLAGS=-lm
SVGALDFLAGS=-lvga

SOFT_LDFLAGS=$(shell pkg-config --libs sdl3)
SOFT_CFLAGS=$(shell pkg-config --cflags sdl3)

MESAGLLDFLAGS=-L/usr/X11/lib -L/usr/local/lib -L$(MESA_DIR)/lib -lMesaGL -lglide2x -lX11 -lXext -ldl
GLLDFLAGS=-L/usr/X11/lib -L/usr/local/lib -lGL -lX11 -lXext -ldl -lXxf86dga -lXxf86vm -lm
GLCFLAGS=-DGLQUAKE -I$(MESA_DIR)/include -I/usr/include/glide


#############################################################################
# Common setup
#############################################################################

TARGETS=$(BUILDDIR)/bin/quake.soft
# $(BUILDDIR)/bin/glquake
# $(BUILDDIR)/bin/glquake.glx

build-debug:
	@-mkdir $(BUILD_DIR) \
		$(BUILD_DEBUG_DIR) \
		$(BUILD_DEBUG_DIR)/bin \
		$(BUILD_DEBUG_DIR)/glquake \
		$(BUILD_DEBUG_DIR)/soft
	$(MAKE) targets BUILDDIR=$(BUILD_DEBUG_DIR) CFLAGS="$(DEBUG_CFLAGS)"

build-release:
	@-mkdir $(BUILD_DIR) \
		$(BUILD_RELEASE_DIR) \
		$(BUILD_RELEASE_DIR)/bin \
		$(BUILD_RELEASE_DIR)/glquake \
		$(BUILD_RELEASE_DIR)/soft
	$(MAKE) targets BUILDDIR=$(BUILD_RELEASE_DIR) CFLAGS="$(RELEASE_CFLAGS)"

all: build-debug build-release
targets: $(TARGETS)

#############################################################################
# Software Quake
#############################################################################

# Software-rendered quake source files
SOFT_SRCNAMES = \
	cl_demo.c \
	cl_input.c \
	cl_main.c \
	cl_parse.c \
	cl_tent.c \
	chase.c \
	cmd.c \
	common.c \
	console.c \
	crc.c \
	cvar.c \
	\
	draw.c \
	d_edge.c \
	d_fill.c \
	d_init.c \
	d_modech.c \
	d_part.c \
	d_polyse.c \
	d_scan.c \
	d_sky.c \
	d_sprite.c \
	d_surf.c \
	d_vars.c \
	d_zpoint.c \
	\
	host.c \
	host_cmd.c \
	keys.c \
	menu.c \
	mathlib.c \
	model.c \
	net_dgrm.c \
	net_loop.c \
	net_main.c \
	net_vcr.c \
	net_udp.c \
	net_bsd.c \
	nonintel.c \
	pr_cmds.c \
	pr_edict.c \
	pr_exec.c \
	r_aclip.c \
	r_alias.c \
	r_bsp.c \
	r_light.c \
	r_draw.c \
	r_efrag.c \
	r_edge.c \
	r_misc.c \
	r_main.c \
	r_sky.c \
	r_sprite.c \
	r_surf.c \
	r_part.c \
	r_vars.c \
	screen.c \
	sbar.c \
	sv_main.c \
	sv_phys.c \
	sv_move.c \
	sv_user.c \
	zone.c	\
	view.c	\
	wad.c \
	world.c \
	\
	in_sdl.c \
	sys_sdl.c \
	vid_sdl.c \
	cd_null.c \
	snd_dma.c \
	snd_mem.c \
	snd_mix.c \
	snd_sdl.c
# snd_linux.c
# snd_null.c
# cd_linux.c \ # sys_linux.c \ # vid_x.c \ # snd_null.c # snd_dma.c snd_mem.c snd_mix.c snd_linux.c

SOFT_SRCS=$(patsubst %.c, src/%.c, $(SOFT_SRCNAMES))
# Create targets for **all** c files for SOFT, but use only chosen ones
SOFT_OBJS = $(patsubst %.c, $(BUILDDIR)/soft/%.o, $(SOFT_SRCNAMES))
SOFT_DEPS = $(SOFT_OBJS:.o=.d)

-include $(SOFT_DEPS)

$(BUILDDIR)/soft/%.o: src/%.c
	$(CC) $(CFLAGS) $(SOFT_CFLAGS) -o $@ -c $<

$(BUILDDIR)/bin/quake.soft: $(SOFT_OBJS)
	$(CC) $(CFLAGS) -o $@ $(SOFT_OBJS) $(SOFT_LDFLAGS) $(LDFLAGS)

#############################################################################
# OpenGL Quake
#############################################################################

GL_SRCNAMES = \
	cl_demo.c \
	cl_input.c \
	cl_main.c \
	cl_parse.c \
	cl_tent.c \
	chase.c \
	cmd.c \
	common.c \
	console.c \
	crc.c \
	cvar.c \
	\
	gl_draw.c \
	gl_mesh.c \
	gl_model.c \
	gl_refrag.c \
	gl_rlight.c \
	gl_rmain.c \
	gl_rmisc.c \
	gl_rsurf.c \
	gl_screen.c \
	gl_test.c \
	gl_warp.c \
	\
	host.c \
	host_cmd.c \
	keys.c \
	menu.c \
	mathlib.c \
	net_dgrm.c \
	net_loop.c \
	net_main.c \
	net_vcr.c \
	net_udp.c \
	net_bsd.c \
	pr_cmds.c \
	pr_edict.c \
	pr_exec.c \
	r_part.c \
	sbar.c \
	sv_main.c \
	sv_phys.c \
	sv_move.c \
	sv_user.c \
	zone.c	\
	view.c	\
	wad.c \
	world.c \
	cd_linux.c \
	sys_linux.c \
	snd_dma.c \
	snd_mem.c \
	snd_mix.c \
	snd_linux.c

GL_SRCS = $(patsubst %.c, src/%.c, $(GL_SRCNAMES))

GL_OBJS = $(patsubst %.c, $(BUILDDIR)/glquake/%.o, $(GL_SRCNAMES))

GLSVGA_OBJS=$(BUILDDIR)/glquake/gl_vidlinux.o

GLX_OBJS=$(BUILDDIR)/glquake/gl_vidlinuxglx.o

$(BUILDDIR)/glquake/%.o: src/%.c
	$(CC) $(CFLAGS) $(GLCFLAGS) -o $@ -c $<

$(BUILDDIR)/bin/glquake : $(GL_OBJS) $(GLSVGA_OBJS)
	$(CC) $(CFLAGS) -o $@ $(GL_OBJS) $(GLSVGA_OBJS) $(MESAGLLDFLAGS) $(SVGALDFLAGS) $(LDFLAGS)

$(BUILDDIR)/bin/glquake.glx : $(GL_OBJS) $(GLX_OBJS)
	$(CC) $(CFLAGS) -o $@ $(GL_OBJS) $(GLX_OBJS) $(GLLDFLAGS) $(LDFLAGS)

clean: clean-debug clean-release
	rm -f squake.spec glquake.spec quake.x11.spec

clean-debug:
	$(MAKE) clean2 BUILDDIR=$(BUILD_DEBUG_DIR) CFLAGS="$(DEBUG_CFLAGS)"

clean-release:
	$(MAKE) clean2 BUILDDIR=$(BUILD_RELEASE_DIR) CFLAGS="$(DEBUG_CFLAGS)"

clean2:
	-rm -f $(SOFT_OBJS) $(GL_OBJS) $(GLSVGA_OBJS) $(GLX_OBJS)
