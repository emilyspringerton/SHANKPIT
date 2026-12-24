# The tablet's controls on a computer, to try them without a tablet: bin/shank_lobby_touch. A finger is an SDL finger, so a touch screen,
# or the autopilot's fdown / fmove / fup steps (x,y[,id] in window pixels): SHANKPIT_AUTOPILOT="4000:fdown:640,300;4100:fup:640,300".
.PHONY: lobby-touch
lobby-touch:
	$(MAKE) --no-print-directory lobby TOUCH=1
