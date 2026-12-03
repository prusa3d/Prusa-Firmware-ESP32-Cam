#!/bin/bash
#
# Generates WebPage.h of the firmware from the files of the web interface.
# Every file replaces the content of its "const char <name>[] PROGMEM = R"rawliteral(...)rawliteral";"
# block, the rest of WebPage.h stays untouched.

set -e

webpage_path=../ESP32_PrusaConnectCam/src/web/WebPage.h

# file of the web interface -> name of the variable in WebPage.h
files=(
	index.html:index_html
	page_auth.html:page_auth_html
	page_wifi.html:page_wifi_html
	page_config.html:page_config_html
	page_system.html:page_system_html
	page_temperature.html:page_temperature_html
	styles.css:styles_css
	scripts.js:scripts_js
	license.html:license_html
	gtac.html:gtac_html
	privacypolicy.html:privacypolicy_html
	cookies.html:cookies_html
)

cd "$(dirname "$0")"
[ $# -ge 1 ] && webpage_path=$1

echo "Starting the WebPage.h generator"
cp "${webpage_path}" WebPage.h.tmp

for item in "${files[@]}"; do
	file=${item%%:*}
	variable=${item##*:}
	echo "Generating ${file}"
	if ! grep -q "^const char ${variable}\[\] PROGMEM = R\"rawliteral(" WebPage.h.tmp; then
		echo "Error: ${variable} not found in ${webpage_path}" >&2
		rm -f WebPage.h.tmp
		exit 1
	fi
	awk -v file="${file}" -v start="const char ${variable}[] PROGMEM = R\"rawliteral(" '
		index($0, start) == 1 {
			print start
			while ((getline line < file) > 0) print line
			print ")rawliteral\";"
			skip = 1
		}
		skip { if (/rawliteral";/) skip = 0; next }
		{ print }
	' WebPage.h.tmp > WebPage.h.new
	mv WebPage.h.new WebPage.h.tmp
done

# CRLF line endings in the whole WebPage.h, the same as the other files of the firmware
sed -i 's/\r*$/\r/' WebPage.h.tmp

mv WebPage.h.tmp "${webpage_path}"
echo "WebPage.h generated successfully"
