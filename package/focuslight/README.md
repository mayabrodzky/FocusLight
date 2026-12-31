# FocusLight package

Config.in declares the package and selects libgpiod, libgpiod tools and
libxml2. focuslight.mk uses the BR2_EXTERNAL source tree's app directory
as a local source, compiles with the Buildroot target compiler, and
installs the two target programs in /usr/bin and the two XML profiles
in /etc. Host test binaries are not used in the target build.
