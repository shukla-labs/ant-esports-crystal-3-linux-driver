PREFIX  ?= /usr/local
CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wextra

BIN       = ant_display
SERVICE   = ant-display.service
UDEV_RULE = 70-ant-display.rules
SVC_USER  = ant-display

.PHONY: all install uninstall clean

all: $(BIN)

$(BIN): ant_display.c
	$(CC) $(CFLAGS) -o $@ $<

install: $(BIN)
	id -u $(SVC_USER) >/dev/null 2>&1 || \
		useradd --system --no-create-home --home-dir /nonexistent --shell /usr/sbin/nologin $(SVC_USER)
	install -Dm755 $(BIN) $(PREFIX)/bin/$(BIN)
	install -Dm644 $(UDEV_RULE) /etc/udev/rules.d/$(UDEV_RULE)
	sed 's|/usr/local/bin/|$(PREFIX)/bin/|' $(SERVICE) > /etc/systemd/system/$(SERVICE)
	chmod 644 /etc/systemd/system/$(SERVICE)
	udevadm control --reload
	udevadm trigger --action=add --subsystem-match=hidraw
	systemctl daemon-reload
	systemctl enable --now $(SERVICE)
	systemctl restart $(SERVICE)

uninstall:
	-systemctl disable --now $(SERVICE)
	rm -f /etc/systemd/system/$(SERVICE) /etc/udev/rules.d/$(UDEV_RULE) $(PREFIX)/bin/$(BIN)
	systemctl daemon-reload
	udevadm control --reload
	-userdel $(SVC_USER)

clean:
	rm -f $(BIN)
