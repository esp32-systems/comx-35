# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      emulator.make
#       Purpose :   Build and run an application under the runtime (SDL emulator)
#       Date :      4th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk)
#
# *******************************************************************************************
# *******************************************************************************************
#
#       "make run" in an application directory compiles the application with the
#       runtime and runs it. The build goes in build/emulator. It is run from the runtime
#       directory, so files are read from and written to $(ROOTDIR)runtime/storage.
#       ARGS="..." passes options to the application, e.g. make run ARGS="-debug".
#       The program is also copied to build/<APPNAME> in the project root.
#
EMULATOR_BUILD = $(CURDIR)/build/emulator
#
#       On Windows (MSYS2) CMake wants C:/... paths, not /c/..., and the MSYS makefiles.
#
ifeq ($(OS_NAME),Windows)
CMAKEPATH = $(shell cygpath -m $(1))
CMAKEGENERATOR = -G "MSYS Makefiles"
else
CMAKEPATH = $(1)
CMAKEGENERATOR =
endif

run:
	cmake $(CMAKEGENERATOR) -S $(call CMAKEPATH,$(ROOTDIR)runtime) -B $(call CMAKEPATH,$(EMULATOR_BUILD)) -DROOTDIR=$(call CMAKEPATH,$(ROOTDIR)) -DAPPDIR=$(call CMAKEPATH,$(CURDIR)) -DBACKSLASH=$(BACKSLASH) -DCPU_DEBUGGER=$(if $(filter 1,$(CPU_DEBUGGER)),ON,OFF)
	$(MAKE) -C $(EMULATOR_BUILD) -j10
	mkdir -p $(ROOTDIR)../build
	cp $(EMULATOR_BUILD)/runtime $(ROOTDIR)../build/$(APPNAME)
	cd $(ROOTDIR)runtime ; $(EMULATOR_BUILD)/runtime $(ARGS)

.PHONY: run
