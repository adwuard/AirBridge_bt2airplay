# No target flashes a device, provisions a license or publishes the panel.
.PHONY: help deps preview oled guide production test audio panel dispatch standalone tuya package direct-package
help:
	@printf '%s\n' 'make deps                 Install panel dependencies and pinned TuyaOpen Core' \
	  'make preview | oled       Generate offline demos' \
	  'make guide | production   Export the illustrated manual or fabrication kit' \
	  'make test                 Run audio, panel and integration checks after deps' \
	  'make standalone           Build local firmware with active ESP-IDF 6.0.1' \
	  'make tuya                 Build cloud firmware with ESP-IDF 5.4 after deps' \
	  'make direct-package      Build and package local firmware and sources' \
	  'make package              Verify and package Tuya firmware and panel after deps'
deps: tuya/panel/node_modules/.airbridge-installed
	sh tuya/tools/bootstrap.sh
tuya/panel/node_modules/.airbridge-installed: tuya/panel/package-lock.json tuya/panel/package.json tuya/panel/.npmrc
	cd tuya/panel && npm ci --ignore-scripts
	touch $@
preview: tuya/panel/node_modules/.airbridge-installed
	cd tuya/panel && npm run preview
oled:
	python3 standalone/ui-tools/console.py
guide:
	python3 tuya/tools/guide.py
production:
	python3 tools/production.py
test: audio panel dispatch
audio:
	python3 -m unittest -v standalone.tests.test_direct
panel: tuya/panel/node_modules/.airbridge-installed
	cd tuya/panel && npm run check
dispatch: tuya/panel/node_modules/.airbridge-installed
	sh tuya/tools/test.sh
standalone:
	cd standalone && idf.py build
direct-package: standalone
	python3 standalone/package_firmware.py
tuya:
	bash tuya/tools/build.sh
package: tuya panel preview
	python3 tuya/tools/package.py
