# The tablet's controls on a computer, to try them without a tablet: bin/shank_lobby_touch. A finger is an SDL finger, so a touch screen,
# or the autopilot's fdown / fmove / fup steps (x,y[,id] in window pixels): SHANKPIT_AUTOPILOT="4000:fdown:640,300;4100:fup:640,300".
.PHONY: lobby-touch
lobby-touch:
	$(MAKE) --no-print-directory lobby TOUCH=1

# Every SDL call the client makes on Android, looked for in the tablet's own SDL (android-og/native/og_sdl.c). Run it before a push that uses
# a new one: the APK is only linked in CI. OG_INC="-I..." if SDL2's and gl4es' headers are not the system's. Seconds.
.PHONY: check-og-sdl
check-og-sdl:
	scripts/check_og_sdl.sh $(OG_INC)
