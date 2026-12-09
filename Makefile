# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Top level makefile : builds or cleans every application
#       Date :      9th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk)
#
# *******************************************************************************************
# *******************************************************************************************
#
#		make / make build 	configure (if not already done) and compile every app
#		make cmake 			reconfigure every app
#		make compile 		compile every app (must already be configured)
#		make clean 			remove every app's build directory
#		make list 			show the apps that will be processed
#
# *******************************************************************************************

APPS := $(patsubst %/Makefile,%,$(wildcard source/apps/*/Makefile))

.PHONY: build cmake compile clean list

build:
	@for app in $(APPS); do \
		echo "==== $$app ====" ; \
		if [ ! -f $$app/build/Makefile ]; then $(MAKE) -C $$app cmake || exit 1; fi ; \
		$(MAKE) -C $$app compile || exit 1; \
	done

cmake compile clean:
	@for app in $(APPS); do \
		echo "==== $$app : $@ ====" ; \
		$(MAKE) -C $$app $@ || exit 1; \
	done

list:
	@for app in $(APPS); do echo $$app; done
