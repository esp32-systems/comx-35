# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      pico.Windows.make
#       Purpose :   Pico makefile, for MSYS2 (UCRT64) on Windows. Only the runtime
#                   (make run) has been tried on Windows : the board settings are a guess.
#       Date :      4th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk)
#
# *******************************************************************************************

# *******************************************************************************************
#
#									Target ARM or RISCV
#
# *******************************************************************************************

#TARGET=ARM
TARGET=RISCV

# *******************************************************************************************
#
#						Pico SDK : downloaded automatically by CMake.
#				To use an installed copy instead, uncomment and set this.
#
# *******************************************************************************************

#export PICO_SDK_PATH=/c/pico/pico-sdk

# *******************************************************************************************
#
#				Select one or the other.  Note: if you switch cores, you will have
#				to upload a working core via UF2/Boot before the debug connection 
#				will work.
#
# *******************************************************************************************
ifeq ($(TARGET),ARM)
#
# 		Platform selection. (ARM)
#
PLATFORM = rp2350
else
#
#		Platform selection (RISCV)
#
PLATFORM = rp2350-riscv
export PICO_TOOLCHAIN_PATH=/c/pico/corev-openhw-gcc-windows
export PICO_RISCV_TOOLCHAIN_PATH=/c/pico/corev-openhw-gcc-windows
endif
#
#		Serial debugging port.
#
PICO_SERIAL_PORT = /dev/ttyS2                                                     # COM3 (COMn is /dev/ttyS(n-1))
PICO_SERIAL_BAUD_RATE = 115200
#
#		Debug upload
#
UPLOADER = openocd 
UPCONFIG = -f interface/cmsis-dap.cfg -f target/$(PLATFORM).cfg 
UPCOMMANDS = -c "adapter speed 5000" -c "program build/$(APPNAME).elf verify reset exit"

compile: 
	cd build ; make -j10

cmake:
	mkdir -p build
	rm -f build/CMakeCache.txt 
	rm -rf build/CMakeFiles build/generated build/pico-sdk build/pioasm build/pioasm-install
	rm -f build/CMakeDoxy* build/pico_flash*
	cd build ; cmake -DPICO_PLATFORM=$(PLATFORM) -DROOTDIR=$(ROOTDIR) -DCPU_DEBUGGER=$(if $(filter 1,$(CPU_DEBUGGER)),ON,OFF) $(if $(PICO_SDK_PATH),-DPICO_SDK_PATH=$(PICO_SDK_PATH)) ..

upload: compile
	$(UPLOADER) $(UPCONFIG) $(UPCOMMANDS)

serial:
	picocom -b $(PICO_SERIAL_BAUD_RATE) $(PICO_SERIAL_PORT)

clean:
	rm -rf build

all: compile upload serial

arm:
	cp $(ROOTDIR)prebuilt/blinky_arm.uf2 /e/
riscv:
	cp $(ROOTDIR)prebuilt/blinky_riscv.uf2 /e/
	
include $(BUILDENVDIR)emulator.make
