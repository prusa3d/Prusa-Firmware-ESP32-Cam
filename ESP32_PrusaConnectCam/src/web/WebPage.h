/**
   @file WebPage.h

   @brief Here is saved root WEB page

   @author Miroslav Pivovarsky
   Contact: miroslav.pivovarsky@gmail.com

   https://codebeautify.org/remove-extra-spaces

   @bug: no know bug
*/

#pragma once

#define MSG_REBOOT_MCU        "Reboot process started, wait several seconds for mcu to boot up. You can close this window now"
#define MSG_SAVE_OK_REBOOT    "Save OK. Please reboot MCU"            ///< WEB app msg save OK
#define MSG_SAVE_OK_WIFI      "Save OK. Connecting to Wi-Fi. Please wait several second"
#define MSG_SAVE_OK           "Save cfg OK"                           ///< WEB app msg save OK
#define MSG_SAVE_NOTOK        "Save cfg NOT OK!"                      ///< WEB app msg save NOT OK
#define MSG_SCANNING          "Scanning Wi-Fi networks. Wait 8s..."   ///< WEB app msg Scanning wifi
#define MSG_WIFI_EAP_NOT_CFG  "Wi-Fi Enterprise not enabled. Save the Wi-Fi network name (SSID), username and password first"
#define MSG_UPDATE_START      "Start updating"

/* ------------------------------------------------------------------------------------------------------------ */
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html lang="en">
<head>
	<meta charset="utf-8">
	<meta name="viewport" content="width=device-width, initial-scale=1">
	<link rel="icon" href="/favicon.svg" type="image/svg+xml">
	<link rel="stylesheet" type="text/css" href="styles.css?v=2.5.2">
	<script>
		/* set the theme before the first paint: the choice saved in this browser, otherwise the setting of the system */
		try { var theme = localStorage.theme; } catch (error) {}
		document.documentElement.dataset.theme = theme || (matchMedia('(prefers-color-scheme: dark)').matches ? 'dark' : 'light');
	</script>
	<script src="scripts.js?v=2.5.2" defer></script>
</head>
<body>
	<nav>
	<img src="esp32_cam.svg" id=logo alt="Logo image" />
	</nav>
	<hr>
	<div class="layout">
		<aside class="side">
			<img id="photo" data-act="zoom"/>
			<p class="p1"><span id="photo_label">Photo taken:</span> <b id="photo_info">-</b></p>
			<p class="p1">Trigger interval: <b><span id="refreshInterval" data-bind="refreshInterval"></span>s</b></p>
			<p class="p1 upload-off" data-bind="snapshotUploadStatus"></p>
			<div class="shot-actions">
				<button class="btn" data-act="run" data-url="/action_capture">Refresh Snapshot</button>
				<button class="btn" data-act="run" data-url="/action_send" data-msg="Sending snapshot...">Send snapshot</button>
				<button class="btn" data-act="open" data-url="saved-photo.jpg">Download snapshot</button>
				<button class="btn" id="stream_btn" data-act="stream">Start stream</button>
			</div>
		</aside>
		<div class="main">
		<div id="cfg">
			<div id="cfg_bar">
				<div id="links">
					<li><a href="page_config.html?v=2.5.2">Camera</a></li>
					<li><a href="page_wifi.html?v=2.5.2">Wi-Fi</a></li>
					<li><a href="page_auth.html?v=2.5.2">Authentication</a></li>
					<li><a href="page_system.html?v=2.5.2">System</a></li>
					<li><a href="page_temperature.html?v=2.5.2">Temperature</a></li>
				</div>
				<ul class="actions">
					<li><a title="Switch light / dark theme" href="#" data-act="theme"><svg class="ico" viewBox="0 0 24 24"><circle cx="12" cy="12" r="8"/><path d="M12 4a8 8 0 0 1 0 16z" fill="currentColor"/></svg><span>Theme</span></a></li>
					<li><a title="Turn the LED light on / off" href="#" data-act="run" data-url="/action_led" data-reload="200"><svg class="ico" id="light-icon" viewBox="0 0 24 24"><path class="bulb" d="M12 3a6 6 0 0 0-3.5 10.9c.6.5 1 1.2 1 2.1h5c0-.9.4-1.6 1-2.1A6 6 0 0 0 12 3z"/><path d="M9.5 18.5h5M10.5 21h3"/></svg><span>Light</span></a></li>
					<li><a title="Reload the page" href="#" data-act="reload"><svg class="ico" viewBox="0 0 24 24"><path d="M20 4v5h-5M19 14.5a7.5 7.5 0 1 1-1.8-7.8L20 9"/></svg><span>Refresh</span></a></li>
					<li><a title="Reboot the camera" href="#" data-act="run" data-url="/action_reboot" data-msg="Reboot process started, wait several seconds for mcu to boot up. You can close this window now."><svg class="ico" viewBox="0 0 24 24"><path d="M12 3v8M7.5 6.5a7.5 7.5 0 1 0 9 0"/></svg><span>Reboot</span></a></li>
				</ul>
			</div>
		</div>
			<hr>
			<div id="content">
			</div>
		</div>
	</div>
	<table id=botton><tr>
		<td><p class=p2>Prusa Connect ESP32 cam</p> <p class=p3>Web UI <span id="web-version">2.5.2</span></p> </td>
		<td><p class=p3>Author</p> <p class=p2>Miroslav Pivovarsky</p> </td>
		<td><a class=p3 href="https://forum.prusa3d.com/forum/prusa-connect-prusalink" id="forum-link" target="_blank" rel="noopener">Forum</a> | <a class=p3 href="https://help.prusa3d.com/guide/esp-camera-for-prusa-connect_390199" id="help-link" target="_blank" rel="noopener">Help</a> | <a href="license.html" class=p3>Licence</a> | <a href="gtac.html" class=p3>General Terms and Conditions</a> | <a href="privacypolicy.html" class=p3>Privacy Policy</a> | <a href="cookie.html" class=p3>Cookie Preferences</a> </td>
		<td><a href="https://github.com/Prusa-Development/Prusa-Firmware-ESP32-Cam/" id="github-link" target="_blank" rel="noopener"><svg height="25"><image href="github-icon.svg"></svg></a></td>
	</tr></table>
</body>
</html>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char page_auth_html[] PROGMEM = R"rawliteral(
	<center>
		<table id="auth_tb">
			<tr><td class=pa3>Set web authentication</td><td></td></tr>
			<tr><td class=pa1 align="right">WEB authentication </td><td><label class="switch"><input type="checkbox" name="basicauth_enable" id="authid" data-bind="auth" data-set="basicauth_cfg?basicauth_enable="><span class="checkbox_slider round"></span></label> <span class=pa1 id="status_auth" data-on="auth"></span></td></tr>
			<tr><td class=pa1 align="right">Username </td><td><input type="text" name="auth_username" id="auth_username" data-bind="auth_username"></td></tr>
			<tr><td class=pa1 align="right">Password </td><td><input type="password" name="auth_password" id="auth_password"><span class="toggle-password" data-act="eye" title="Show / hide password"><svg class="ico" id="eye-icon" viewBox="0 0 24 24"><path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z"/><circle cx="12" cy="12" r="2.8"/><path class="slash" d="M4 4l16 16"/></svg></span></td></tr>
			<tr><td class=pa1 align="right">Confirm Password </td><td><input type="password" name="auth_password_confirm" id="auth_password_confirm"><span class="toggle-password" data-act="eye" title="Show / hide password"><svg class="ico" id="eye-icon-confirm" viewBox="0 0 24 24"><path d="M2 12s3.6-6.5 10-6.5S22 12 22 12s-3.6 6.5-10 6.5S2 12 2 12z"/><circle cx="12" cy="12" r="2.8"/><path class="slash" d="M4 4l16 16"/></svg></span><span id="pass_match" title="Passwords match / do not match"><svg class="ico" viewBox="0 0 24 24"><path class="yes" d="M5 12.5l4.5 4.5L19 7.5"/><path class="no" d="M6 6l12 12M18 6L6 18"/></svg></span></td></tr>
			<tr><td></td><td><button class="btn_save_a" data-act="form" data-url="basicauth_cfg" data-fields="auth_username=auth_username,auth_password=auth_password">Save</button></td></tr>
		</table>
	</center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char page_wifi_html[] PROGMEM = R"rawliteral(
	<table id="center_tb">
		<tr><td></td><td style="width:86%">
			<p class="w1">Connection status</p>
			<p class="w2">Status: <span id="wifi_network_status" data-bind="wifi_network_status"></span></p>
			<p class="w2">SSID: <span id="ssid" data-bind="ssid"></span></p>
			<p class="w2">Signal: <span id="main-wifi-signal" ></span><span id="rssi_percentage" data-bind="rssi_percentage"></span>% / <span id="rssi" data-bind="rssi"></span>dBm</p>
			<p class="w2">IP Address: <span id="ip" data-bind="ip"></span></p>
			<p class="w2">mDNS: http://<span id="mdns" data-bind="mdns"></span>.local</p>
		</td><td></td></tr>
		<tr><td></td><td style="width:86%">
			<br>
			<p class="w1">Available networks</p>
			</td><td></td></tr>
			<tr><td></td><td style="width:86%">
			<table id="wifi_ntw">
				<colgroup>
					<col style="width: 30%;">
					<col style="width: 35%;">
					<col style="width: 15%;">
					<col style="width: 20%;">
				</colgroup>
				<tr>
					<th>Network name (SSID)</th>
					<th>Signal strength (RSSI)</th>
					<th>Channel</th>
					<th>Encryption</th>
				</tr>
			</table>
		</td><td></td></tr>
		<tr><td></td><td style="width:86%" align="right">
			<button class="btn" data-act="scan">Scan Wi-Fi networks</button>
			<br>
		</td><td></td></tr>
		<tr><td></td><td style="width:86%">
			<br>
			<table>
				<tr><td class="w1">Connect to Wi-Fi network</td></tr>
				<tr><td class="w2"  align="right">Wi-Fi network name (SSID) </td><td><input type="text" name="wifi_ssid" id="wifi_ssid_id" ></td></tr>
				<tr><td class="w2"  align="right">Password </td><td><input type="password" name="wifi_pass" id="wifi_pass_id"></td></tr>
				<tr><td></td><td align="center"><button class="btn_save_w" data-act="form" data-url="wifi_cfg" data-fields="wifi_ssid=wifi_ssid_id,wifi_pass=wifi_pass_id">Save & Connect</button></td></tr>
			</table>
		</td><td></td></tr>
	</table>
	<br>
	<center>
		<button class="btn_collapsible_wifi" data-act="collapse">Advanced Wi-Fi settings</button>
	</center>
	<div class="content_wifi">
		<br>
		<table id="wificfg_tb">
			<tr><td class="w1">Advanced Wi-Fi settings</td></tr>
			<tr><td class="w2" align="right">Enable service AP </td><td><label class="switch"><input type="checkbox" name="serviceap_enable" id="serviceapid" data-bind="serviceap" data-set="set_bool?serviceap_enable="><span class="checkbox_slider round"></span></label> <span class="w1" id="status_serviceap" data-on="serviceap"></span></td></tr>
			<tr><td style="height: 10px;"></td></tr>
			<tr><td class="w2" align="right">Wi-Fi client IPv4 Method</td><td><label for="loglevel"></label>
				<select class="select" id="ipcfgid" data-bind="ip_cfg" name="ipcfg" data-set="set_int?ipcfg=" data-say>
					<option value="0">DHCP</option>
					<option value="1">Manual (static IP)</option>
				</select>
			</td></tr>
			<tr><td class="w2" align="right">IP address</td><td><input type="text" name="net_ip" id="net_ip_id" data-bind="net_ip"></td></tr>
			<tr><td class="w2" align="right">Subnet mask</td><td><input type="text" name="net_mask" id="net_mask_id" data-bind="net_mask"></td></tr>
			<tr><td class="w2" align="right">Default gateway</td><td><input type="text" name="net_gw" id="net_gw_id" data-bind="net_gw"></td></tr>
			<tr><td class="w2" align="right">DNS server</td><td><input type="text" name="net_dns" id="net_dns_id" data-bind="net_dns"></td></tr>
			<tr><td></td><td align="center"><button class="btn_save_w" data-act="form" data-url="wifi_net_cfg" data-fields="ip=net_ip_id,mask=net_mask_id,gw=net_gw_id,dns=net_dns_id">Save</button></td></tr>
			<tr><td style="height: 10px;"></td></tr>
			<tr><td class="w2" align="right">Enable Wi-Fi Enterprise (WPA2/WPA3, PEAP) </td><td><label class="switch"><input type="checkbox" name="wpa2_eap_enable" id="wpa2_eapid" data-bind="wpa2_eap" data-set="set_bool?wpa2_eap_enable=" data-say><span class="checkbox_slider round"></span></label> <span class="w1" id="status_wpa2_eap" data-on="wpa2_eap"></span></td></tr>
			<tr><td class="w2" align="right">Anonymous identity (optional)</td><td><input type="text" name="wpa2_eap_identity" id="wpa2_eap_identity_id" data-bind="wpa2_eap_identity"></td></tr>
			<tr><td class="w2" align="right">Username</td><td><input type="text" name="wpa2_eap_user" id="wpa2_eap_user_id" data-bind="wpa2_eap_user"></td></tr>
			<tr><td class="w2" align="right">Password</td><td><input type="password" name="wpa2_eap_pass" id="wpa2_eap_pass_id"></td></tr>
			<tr><td></td><td class="w2">Wi-Fi network name (SSID) is from "Connect to Wi-Fi network". Server certificate is not verified.</td></tr>
			<tr><td></td><td align="center"><button class="btn_save_w" data-act="form" data-url="wifi_wpa2_eap" data-fields="identity=wpa2_eap_identity_id,user=wpa2_eap_user_id,pass=wpa2_eap_pass_id">Save</button></td></tr>
		</table>
	</div>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char page_config_html[] PROGMEM = R"rawliteral(
	<center><table id="data">
		<tr><td class="ps3">Basic settings</td><td></td></tr>
		<tr><td class="pc1" title="Unique identifier used to authenticate camera connections to PrusaConnect server. Must match token configured in Prusa web interface.">Connect Token</td><td ><input type="text" name="token" id="tokenid" data-bind="token" >&nbsp;<button class="btn_save" data-act="save" data-from="tokenid" data-set="set_token?token=" data-say>Save</button></td></tr>
		<tr><td class="pc1" title="Unique camera identifier for Prusa Connect. Generated automatically from the camera ID and MAC address.">Fingerprint</td><td class=pc2 id="fingerprint" data-bind="fingerprint"></td></tr>
		<tr><td class="pc1" title="How often the photo is taken and sent to Prusa Connect. With Save images to microSD enabled, the photo is also saved to the card.">Trigger Interval [s]</td><td ><input type="text" name="refresh" id="refreshid" data-bind="refreshInterval" >&nbsp;<button class="btn_save" data-act="save" data-from="refreshid" data-set="set_int?refresh=" data-say>Save</button></td></tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		<tr><td class="pc1" title="JPEG quality. Higher quality means bigger photos and slower upload.">Image quality</td><td class="pc2">Low <input type="range" class="slider" name="photo_quality" id="photo_qualityid" data-bind="photoquality" min="10" max="63" step="1" data-set="set_int?photo_quality="> High</td></tr>
		<tr>
			<td class="pc1" title="Image resolution. Higher resolutions use more memory and bandwidth, which reduces framerate in streaming mode.">Resolution</td><td><label for="framesize"></label>
				<select class="select" id="framesizeid" data-bind="framesize" name="framesize" data-set="set_int?framesize=">
					<option value="0">320x240</option>
					<option value="1">352x288</option>
					<option value="2">640x480</option>
					<option value="3">800x600</option>
					<option value="4">1024x768</option>
					<option value="7">1280x720</option>
					<option value="5">1280x1024</option>
					<option value="6">1600x1200</option>
					<option value="8">1920x1080</option>
				</select> <span class="pc1">pixels</span>
			</td>
		</tr>
		<tr>
			<td class="pc1" title="A smaller resolution makes the stream smoother. Photos keep their own resolution, the stream pauses for a moment for each photo.">Stream resolution</td><td>
				<select class="select" id="stream_framesizeid" data-bind="stream_framesize" name="stream_framesize" data-set="set_int?stream_framesize=">
					<option value="255">Same as the photo</option>
					<option value="0">320x240</option>
					<option value="1">352x288</option>
					<option value="2">640x480</option>
					<option value="3">800x600</option>
					<option value="4">1024x768</option>
					<option value="7">1280x720</option>
					<option value="5">1280x1024</option>
					<option value="6">1600x1200</option>
					<option value="8">1920x1080</option>
				</select> <span class="pc1">pixels</span>
			</td>
		</tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		<tr><td class="pc1" title="Overall image brightness adjustment.">Brightness</td><td class="pc2">Low <input type="range" class="slider" name="brightness" id="brightnessid" data-bind="brightness" min="-2" max="2" step="1" data-set="set_int?brightness=">High</td></tr>
		<tr><td class="pc1" title="Difference between light and dark areas.">Contrast</td><td class="pc2">Low <input type="range" class="slider" name="contrast" id="contrastid" data-bind="contrast" min="-2" max="2" step="1" data-set="set_int?contrast="> High</td></tr>
		<tr><td class="pc1" title="Colour saturation">Saturation</td><td class="pc2">Low <input type="range" class="slider" name="saturation" id="saturationid" data-bind="saturation" min="-2" max="2" step="1" data-set="set_int?saturation="> High</td></tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		<tr>
			<td class="pc1" title="Rotate image to match camera orientation.">Image Rotation</td><td><label for="image_rotation"></label>
				<select class="select" id="image_rotationid" data-bind="image_rotation" name="image_rotation" data-set="set_int?image_rotation=">
					<option value="1">0°</option>
					<option value="6">90°</option>
					<option value="3">180°</option>
					<option value="8">270°</option>
				</select>
			</td>
		</tr>
		<tr><td class="pc1" title="Mirror image left-to-right.">Horizontal mirror</td><td class="pc2"><label class="switch"><input type="checkbox" name="hmirror" id="hmirrorid" data-bind="hmirror"  data-set="set_bool?hmirror="><span class="checkbox_slider round"></span></label> <span id="status_hmirror" data-on="hmirror"></span></td></tr>
		<tr><td class="pc1" title="Flip image vertically (upside-down).">Vertical flip</td><td class="pc2"><label class="switch"><input type="checkbox" name="vflip" id="vflipid" data-bind="vflip" data-set="set_bool?vflip="><span class="checkbox_slider round"></span></label> <span id="status_vflip" data-on="vflip"></span></td></tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		<tr><td class="pc1" title="Turn the LED on or off.">LED light</td><td class="pc2"><label class="switch"><input type="checkbox" name="led" id="ledid" data-bind="led" data-set="action_led?/led="><span class="checkbox_slider round"></span></label> <span id="status_led" data-on="led"></span></td></tr>
		<tr><td class="pc1" title="Flash LED when taking image">LED flash</td><td class="pc2"><label class="switch"><input type="checkbox" name="flash" id="flashid" data-bind="flash" data-set="set_bool?flash="><span class="checkbox_slider round"></span></label> <span id="status_flash" data-on="flash"></span></td></tr>
		<tr><td class="pc1" title="How long the flash LED is on before the photo is taken.">Flash duration</td><td class="pc2">Short <input type="range" class="slider" name="flash_time" id="flash_timeid" data-bind="flash_time" min="50" max="1500" step="50" data-set="set_int?flash_time=">Long</td></tr>
		<tr><td class="pc1" title="Current flash duration setting in milliseconds.">Flash duration</td><td class="pc2"><span id="flash_time_value" data-bind="flash_time"></span> ms</td></tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		<tr><td class="pc1" title="Save each photo also to the microSD card (timelapse). Photos are not saved while the stream is running.">Save images to microSD</td><td class="pc2"><label class="switch"><input type="checkbox" name="timelaps" id="timelapsid" data-bind="timelaps" data-set="set_bool?timelaps_enable="><span class="checkbox_slider round"></span></label> <span id="status_timelaps" data-on="timelaps"></span></td></tr>
		<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
	</table></center>
	<center><button class="btn_collapsible" data-act="collapse">Advanced settings</button></center>
	<div class="content">
		<center><table id="data">
			<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr><td class="ps3">Advanced settings</td><td></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Automatic white balance. Adjusts colours to the lighting conditions.">Automatic white balancing</td><td class="pc2"><label class="switch"><input type="checkbox" name="awb" id="awbid" data-bind="awb"  data-set="set_bool?awb="><span class="checkbox_slider round"></span></label> <span id="status_awb" data-on="awb"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Enable/disable automatic gain adjustment for white balance.">Automatic white balancing gain</td><td class="pc2"><label class="switch"><input type="checkbox" name="awb_gain" id="awb_gainid" data-bind="awb_gain"  data-set="set_bool?awb_gain="><span class="checkbox_slider round"></span></label> <span id="status_awb_gain" data-on="awb_gain"></span></td></tr>
			<tr>
				<td class="pc1" title="White balance mode.">Automatic white balancing mode</td><td><label for="wb_mode"></label>
					<select class="select" id="wb_modeid" data-bind="wb_mode" name="wb_mode" data-set="set_int?wb_mode=">
						<option value="0">Auto</option>
						<option value="1">Sunny</option>
						<option value="2">Office</option>
						<option value="3">Home</option>
					</select>
				</td>
			</tr>
			<tr class="cam_full_cfg"><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Automatic Exposure Control: Camera automatically adjusts exposure time based on scene brightness.">Automatic Exposure Control</td><td class="pc2"><label class="switch"><input type="checkbox" name="exposure_ctrl" id="exposure_ctrlid" data-bind="exposure_ctrl" data-set="set_bool?exposure_ctrl="><span class="checkbox_slider round"></span></label> <span id="status_exposure_ctrl" data-on="exposure_ctrl"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Automatic exposure calculated in the image processor (DSP).">Second-stage Exposure Control (AEC2)</td><td class="pc2"><label class="switch"><input type="checkbox" name="aec2" id="aec2id" data-bind="aec2" data-set="set_bool?aec2="><span class="checkbox_slider round"></span></label> <span id="status_aec2" data-on="aec2"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Exposure compensation of the automatic exposure. Only active when Automatic Exposure Control is enabled.">Automatic exposure level</td><td class="pc2">Dark <input type="range" class="slider" name="ae_level" id="ae_levelid" data-bind="ae_level" min="-2" max="2" step="1" data-set="set_int?ae_level="> Bright</td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Manual exposure value of the sensor (0-1200). Only active when Automatic Exposure Control is disabled.">Manual exposure time</td><td class="pc2">Short <input type="range" class="slider" name="aec_value" id="aec_valueid" data-bind="aec_value" min="0" max="1200" step="10" data-set="set_int?aec_value=">Long</td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Current manual exposure value.">Manual exposure time</td><td class="pc2"><span id="aec_value_value" data-bind="aec_value"></span></td></tr>
			<tr class="cam_full_cfg"><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Automatic Gain Control: Camera adjusts sensor gain (light amplification) automatically.">Automatic gain control</td><td class="pc2"><label class="switch"><input type="checkbox" name="gain_ctrl" id="gain_ctrlid" data-bind="gain_ctrl" data-set="set_bool?gain_ctrl="><span class="checkbox_slider round"></span></label> <span id="status_gain_ctrl" data-on="gain_ctrl"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Manual sensor gain. Only active when Automatic Gain Control is DISABLED. Higher values = more amplification = more noise.">Manual gain control level</td><td class="pc2">Low <input type="range" class="slider" name="agc_gain" id="agc_gainid" data-bind="agc_gain" min="0" max="30" step="1" data-set="set_int?agc_gain=">High</td></tr>
			<tr class="cam_full_cfg"><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Bad Pixel Correction: Removes dead/stuck pixels from sensor. Usually enabled.">Bad pixel correction</td><td class="pc2"><label class="switch"><input type="checkbox" name="bpc" id="bpcid" data-bind="bpc" data-set="set_bool?bpc="><span class="checkbox_slider round"></span></label> <span id="status_bpc" data-on="bpc"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="White Pixel Correction: Corrects white pixel defects (always-on pixels). Usually enabled.">White pixel correction</td><td class="pc2"><label class="switch"><input type="checkbox" name="wpc" id="wpcid" data-bind="wpc" data-set="set_bool?wpc="><span class="checkbox_slider round"></span></label> <span id="status_wpc" data-on="wpc"></span></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Raw Gamma Correction: Applies gamma correction to raw sensor data before processing. Affects contrast in shadows/highlights.">Raw gamma correction</td><td class="pc2"><label class="switch"><input type="checkbox" name="raw_gama" id="raw_gamaid" data-bind="raw_gama" data-set="set_bool?raw_gama="><span class="checkbox_slider round"></span></label> <span id="status_raw_gama" data-on="raw_gama"></span></td></tr>
			<tr class="cam_full_cfg"><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr class="cam_full_cfg"><td class="pc1" title="Lens shading correction. Brightens the darker corners of the image (vignetting).">Lens correction</td><td class="pc2"><label class="switch"><input type="checkbox" name="lenc" id="lencid" data-bind="lensc" data-set="set_bool?lenc="><span class="checkbox_slider round"></span></label> <span id="status_lensc" data-on="lensc"></span></td></tr>
		</table></center>
	</div>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char page_system_html[] PROGMEM = R"rawliteral(
	<center>
        <table id="data">
            <tr><td class="ps3">Status</td><td></td></tr>
            <tr><td class="ps1">Prusa Connect Status</td><td class="ps2" id="last_upload_status" data-bind="last_upload_status"></td></tr>
            <tr><td class="ps1">Prusa Connect Socket.IO</td><td class="ps2" id="socketio_status" data-bind="socketio_status"></td></tr>
            <tr><td class="ps1">Wi-Fi mode</td><td class="ps2" id="wifi_mode" data-bind="wifi_mode"></td></tr>
			<tr><td class="ps1">Wi-Fi service AP SSID</td><td class="ps2" id="service_ap_ssid" data-bind="service_ap_ssid"></td></tr>
            <tr><td class="ps1">Uptime</td><td class="ps2" id="uptime" data-bind="uptime"></td></tr>
			<tr><td class="ps1">ESP32 Temperature</td><td class="ps2" id="mcu_temp" data-bind="mcu_temp"></td></tr>
			<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr><td class="ps3">Firmware</td><td></td></tr>
            <tr><td class="ps1">Version</td><td class="ps2" id="sw_ver" data-bind="sw_ver"></td></tr>
			<tr><td class="ps1">Build</td><td class="ps2" id="sw_build" data-bind="sw_build"></td></tr>
			<tr><td class="ps1">FW File</td><td class="ps2" id="fw_file" data-bind="fw_file"></td></tr>

            <tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr><td class="ps3">Configuration</td><td></td></tr>
			<tr><td class="pc1">Camera name & mDNS record</td><td ><input type="text" name="mdns" id="mdnsid" data-bind="mdns" ><span class=pc1>.local</span>&nbsp;<button class="btn_save" data-act="save" data-from="mdnsid" data-set="set_mdns?mdns=" data-say>Save</button></td></tr>
			<tr>
			    <td class="pc1">Log level</td><td><label for="loglevel"></label>
				<select class="select" id="loglevelid" data-bind="log_level" name="loglevel" data-set="set_int?log_level=">
					<option value="0">Error</option>
					<option value="1">Warning</option>
					<option value="2">Info</option>
					<option value="3">Verbose</option>
				</select>
			   </td>
		   </tr>
		   <tr><td class="pc1">Get logs</td><td ><button class="btn_update" data-act="open" data-url="get_logs">Get logs</button></td></tr>
		   <tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
		   <tr><td class="ps3">Micro SD card</td><td></td></tr>
		   <tr><td class="ps1">Card status</td><td class="ps2" id="sd_status" data-bind="sd_status"></td></tr>
		   <tr><td class="ps1">Capacity</td><td class="ps2"><span id="sd_total" data-bind="sd_total"></span> MB</td></tr>
		   <tr><td class="ps1">Available</td><td class="ps2"><div class="progress-container"><div class="progress-bar" id="progress_bar_sd_free" data-bar="sd_free_p">0%</div></div></td></tr>
		   <tr><td class="ps1">Used</td><td class="ps2"><div class="progress-container"><div class="progress-bar" id="progress_bar_sd_used" data-bar="sd_used_p">0%</div></div></td></tr>
        </table>
    </center>
    <br>
    <center>
        <table id="update">
            <tr><td class="ps3">Firmware update</td><td></td></tr>
			<tr><td class="ps1">Available from cloud</td><td class="ps2"><span id="sw_new_ver" data-bind="sw_new_ver"></span> &nbsp;<button class="btn_update" data-act="check">Check for Updates</button></td></tr>
            <tr><td class="ps1">Status</td><td><span class="ps2" id="status">Ready</span></td></tr>
			<tr><td class="ps1">Progress</td><td class="ps2"><div class="progress-container"><div class="progress-bar" id="myProgressBar">0%</div></div></td></tr>
            <tr><td></td><td><input type="file" id="firmwareInput" accept=".bin"></td></tr>
            <tr><td></td><td><input type="submit" class="btn_update" value="Update from File" data-act="upload"></td></tr>
			<tr><td></td><td><input type="submit" class="btn_update" value="Update from Cloud" data-act="cloud"></td></tr>
        </table>
    </center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char page_temperature_html[] PROGMEM = R"rawliteral(
	<center>
		<table>
			<tr><td class=pa3>External temperature sensor DHT22/DHT11</td><td></td></tr>
			<tr><td class=pa1 align="right">Enable sensors</td><td><label class="switch"><input type="checkbox" name="extsens_en" id="extsetsid" data-bind="extsen_en" data-set="set_bool?extsens_enable="><span class="checkbox_slider round"></span></label> <span class=pa1 id="status_extsens" data-on="extsen_en"></span></td></tr>
            <tr><td class="ps1">Sensor status: </td><td class="pa2" id="extsens_stat" data-bind="extsens_stat"></td></tr>
			<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
            <tr>
			    <td class="pa1">Temperature Unit</td><td><label for="temp_unit"></label>
				<select class="select" id="temp_unitid" data-bind="exttemp_unit" name="temp_unit" data-set="set_int?temp_unit=">
					<option value="0">Celsius</option>
					<option value="1">Fahrenheit</option>
				</select>
			   </td>
		    </tr>
			<tr><td style="height: 1px;"></td><td style="height: 1px;"></td></tr>
			<tr><td class="pa1">Temperature</td><td class="pa2" id="ext_temp" data-bind="ext_temp"></td></tr>
            <tr><td class="pa1">Humidity</td><td class="pa2" id="ext_hum" data-bind="ext_hum"></td></tr>
		</table>
	</center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char styles_css[] PROGMEM = R"rawliteral(
/*
 * Design tokens shared with the Prusa Annotate Platform prototype:
 * warm grey surfaces, ink text, one signal orange, bevelled controls.
 * The theme is set in <html data-theme>. The fonts are not downloaded (the camera
 * works offline); Archivo / IBM Plex Mono are used when installed, otherwise the fallbacks.
 */
:root {
    color-scheme: light;
    --ff: 'Archivo', 'Helvetica Neue', Arial, sans-serif;
    --mono: 'IBM Plex Mono', ui-monospace, 'SF Mono', Menlo, monospace;
    --ground: #E6E4DF;
    --surface: #F2F1EE;
    --surface2: #E9E7E2;
    --surface3: #DCD9D2;
    --ink: #191917;
    --ink2: #4A4743;
    --ink3: #605C57;
    --line: #D3CFC8;
    --line2: #BEB9B1;
    --accent: #EE5B23;
    --accent-fill: #CC4613;
    --bar: var(--accent);
    --focus: #191917;
    --ctl: #F8F7F5;
    --ctl-line: #C6C1B8;
    --knob: #FFFFFF;
    --ok: #2F6B3A;
    --crit: #A93226;
    --dis-bg: #E9E7E2;
    --dis-line: #D3CFC8;
    --r-sm: 5px;
    --bevel: inset 0 1px 0 rgba(255, 255, 255, .75);
    --press: inset 0 1px 2px rgba(0, 0, 0, .16);
}
:root[data-theme="dark"] {
    color-scheme: dark;
    --ground: #121110;
    --surface: #1C1B18;
    --surface2: #232220;
    --surface3: #2C2A26;
    --ink: #F0EEE9;
    --ink2: #BBB6AD;
    --ink3: #A09B93;
    --line: #2A2824;
    --line2: #3A3730;
    --accent: #F4682F;
    --bar: var(--accent-fill);
    --focus: #F0EEE9;
    --ctl: #302D28;
    --ctl-line: #413D35;
    --knob: #BBB6AD;
    --ok: #6FB985;
    --crit: #EA8272;
    --dis-bg: #232220;
    --dis-line: #2A2824;
    --bevel: inset 0 1px 0 rgba(255, 255, 255, .055);
    --press: inset 0 1px 3px rgba(0, 0, 0, .6);
}
#github-link svg {
    width: 25px;
}
/* the GitHub icon is black, in the dark theme it is inverted */
[data-theme="dark"] #github-link svg {
    filter: invert(1);
}
body {
    font-family: var(--ff);
    background: var(--ground);
    color: var(--ink);
    -webkit-font-smoothing: antialiased;
}
:focus-visible {
    outline: 2px solid var(--focus);
    outline-offset: 2px;
}
hr {
    border: 0;
    height: 1px;
    background: var(--line2);
    margin-bottom: calc(.5em + 1px);
}
/* texts and controls of the pages (tabs) are 20 % larger */
#content {
    zoom: 1.2;
    padding-left: 67px;   /* 80 px on the screen: the content starts at the left, not in the middle */
}
/* the texts start exactly under the first tab */
#content table {
    border-spacing: 0 2px;
}
#content td:first-child,
#center_tb > tbody > tr > td {
    padding-left: 0;
}
@media (max-width: 1250px) {
    /* a narrower window: less space on the left, nothing overflows */
    #content {
        padding-left: 17px;
    }
    #cfg_bar #links {
        padding-left: 20px;
    }
}
#content center {
    text-align: left;
}
.w2[align],
.pa1[align] {
    text-align: left;
}
#content a {
    color: var(--ink);
    text-decoration-color: var(--line2);
    text-underline-offset: 3px;
}
/* index styles */
.p1 {
    color: var(--ink2);
    font: 400 18px/24px var(--ff);
    margin: 14px 0;
    text-align: center;   /* centred under the snapshot */
}
.p1 b {
    color: var(--ink);
    font-weight: 600;
}
.upload-off {
    color: var(--crit);
}
.upload-off:empty {
    display: none;   /* the text only with the photo upload disabled remotely (Prusa Connect, app) */
}
.p2 {
    text-align: left;
    font: 600 13px/20px var(--ff);
    color: var(--ink2);
    display: inline-block;
}
.p3 {
    text-align: left;
    font: 400 13px/20px var(--ff);
    color: var(--ink3);
    display: inline-block;
}
.p4 {
    text-align: left;
    font: 500 14px/20px var(--ff);
    color: var(--ink2);
}
/* icons drawn in the page: thin square strokes in the colour of the text */
.ico {
    width: 25px;
    height: 25px;
    margin-right: 3px;
    fill: none;
    stroke: currentColor;
    stroke-width: 1.8;
    stroke-linecap: square;
}
/* the LED of the camera is on */
#light-icon.on .bulb {
    fill: var(--accent);
}
#logo {
    margin-left: 38px;   /* in line with the snapshot */
}
#photo {
    display: block;
    box-sizing: border-box;
    width: 100%;
    border: 1px solid var(--line);
    border-radius: var(--r-sm);
    cursor: zoom-in;
}
/* the enlarged snapshot: centred in the window, above everything, the page is dimmed */
#photo.zoomed {
    position: fixed;
    inset: 0;
    z-index: 9999;
    width: 100vw;
    height: 100vh;
    padding: 4vh 4vw;
    object-fit: contain;
    background: rgba(12, 13, 11, .88);
    border: 0;
    border-radius: 0;
    cursor: zoom-out;
}
/* NAVIGATION BAR */
nav {
    display: flex;
    padding: 8px 0;
}
#links li a.active {
    color: var(--ink);
    text-decoration: underline var(--accent);
    text-underline-position: under;
    text-underline-offset: 8px;
    text-decoration-thickness: 2px;
}
/* CFG BAR */
#cfg {
    display: flex;
    flex-direction: column;
    text-align: center;
    font: 600 14px/20px var(--ff);
    color: var(--ink);
}
/* the tabs on the left, the actions of the camera on the right behind a vertical line */
#cfg_bar {
    display: flex;
    flex-wrap: wrap;
    justify-content: space-between;
    text-align: left;
}
#cfg_bar li {
    display: inline-block;
    padding: 4px 10px 14px;
    font-size: 16px;
}
/* the tabs start 80 px from the left, in line with the content below them */
#links {
    padding-left: 80px;
}
#links li:first-child {
    padding-left: 0;
}
.actions {
    display: flex;
    height: 20px;
    margin: 4px 0 14px 8px;
    padding: 0 0 0 12px;
    border-left: 1px solid var(--line2);
}
#cfg_bar .actions li {
    padding: 0 5px;
    font: 500 13px/20px var(--ff);
}
.actions li:last-child {
    padding-right: 0;
}
.actions a {
    display: flex;
    align-items: center;
}
.actions .ico {
    width: 19px;
    height: 19px;
}
/* a narrower window: icons only, the names are in the tooltips */
@media (max-width: 1420px) {
    .actions span {
        display: none;
    }
    .actions .ico {
        margin: 0 2px;
    }
}
#cfg_bar li a {
    text-decoration: none;
    cursor: pointer;
    color: var(--ink2);
}
#cfg_bar li a:hover {
    color: var(--ink);
}
/* LAYOUT: the snapshot with its controls on the left, the tabs with their content on the right */
.layout {
    display: flex;
    align-items: flex-start;
    gap: 32px;
    margin: 16px 8px 40px 38px;
}
.side {
    flex: 0 0 34%;
    max-width: 480px;
    position: sticky;
    top: 12px;
    z-index: 1;   /* the enlarged snapshot has to be above the content of the tabs */
}
.main {
    flex: 1;
    min-width: 0;
}
.main > hr {
    margin-top: 0;
}
.shot-actions {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 10px;
}
/* CHECKBOX SLIDER */
.switch {
    position: relative;
    display: inline-block;
    width: 30px;
    height: 17px;
    vertical-align: middle;
}
.switch input {
    opacity: 0;
    width: 0;
    height: 0;
}
.checkbox_slider {
    position: absolute;
    cursor: pointer;
    top: 0;
    left: 0;
    right: 0;
    bottom: 0;
    background-color: var(--surface3);
    box-shadow: var(--press);
    transition: .2s;
}
.checkbox_slider:before {
    position: absolute;
    content: "";
    height: 13px;
    width: 13px;
    left: 2px;
    bottom: 2px;
    background-color: var(--knob);
    box-shadow: 0 1px 2px rgba(0, 0, 0, .25);
    transition: .2s;
}
input:checked+.checkbox_slider {
    background-color: var(--accent-fill);
}
input:checked+.checkbox_slider:before {
    background-color: #fff;
    transform: translateX(13px);
}
input:focus-visible+.checkbox_slider {
    outline: 2px solid var(--focus);
    outline-offset: 2px;
}
.checkbox_slider.round {
    border-radius: 13px;
}
.checkbox_slider.round:before {
    border-radius: 50%;
}
/* BUTTONS - all the classes of the buttons start with "btn" */
[class^="btn"] {
    text-align: center;
    font: 500 14px/5px var(--ff);
    color: var(--ink);
    background-color: var(--ctl);
    border: 1px solid var(--ctl-line);
    border-radius: 100px;
    box-shadow: var(--bevel), 0 1px 1.5px rgba(0, 0, 0, .07);
    cursor: pointer;
}
[class^="btn"]:hover {
    background-color: var(--surface2);
}
[class^="btn"]:active {
    box-shadow: var(--press);
}
[class^="btn"]:disabled {
    background-color: var(--dis-bg);
    border-color: var(--dis-line);
    color: var(--ink3);
    box-shadow: none;
    cursor: not-allowed;
}
[class^="btn_collapsible"].active {
    border-color: var(--ink);
    box-shadow: inset 0 0 0 1px var(--ink);
}
.btn {
    width: 100%;
    height: 34px;
}
.btn_save {
    width: 69px;
    height: 24px;
}
.btn_save_w,
.btn_save_a,
.btn_update {
    width: 178px;
    height: 24px;
}
.btn_collapsible,
.btn_collapsible_wifi {
    width: 300px;
    height: 24px;
}
/* INPUTS */
input[type=text],
input[type=password],
select {
    font: 13px var(--ff);
    color: var(--ink);
    background: var(--ctl);
    border: 1px solid var(--ctl-line);
    border-radius: var(--r-sm);
    box-shadow: var(--press);
    box-sizing: border-box;
    height: 21px;
    padding: 0 5px;
}
input[type=text],
input[type=password] {
    width: 185px;
}
select {
    height: 19px;
    padding: 0 2px;
}
input[type=file] {
    font: 13px var(--ff);
    color: var(--ink2);
}
input[type=file]::file-selector-button {
    font: 500 13px var(--ff);
    color: var(--ink);
    background: var(--ctl);
    border: 1px solid var(--ctl-line);
    border-radius: 100px;
    box-shadow: var(--bevel);
    padding: 1px 10px;
    cursor: pointer;
}
/* BOTTON table */
#botton {
    width: 100%;
    text-align: center;
    background: var(--surface);
    border-top: 1px solid var(--line);
    box-shadow: var(--bevel);
    bottom: 0;
}
#botton a {
    text-decoration-color: var(--line2);
    text-underline-offset: 3px;
}
#botton a.active {
    color: var(--ink);
}
/* ----- styles config ----- */
.pc1 {
    text-align: left;
    font: 400 11px/5px var(--ff);
    color: var(--ink3);
}
.pc2 {
    text-align: left;
    font: 400 12px/5px var(--ff);
    color: var(--ink);
}
.pc3 {
    text-align: left;
    font: 600 12px/17px var(--ff);
    color: var(--ink);
}
#fingerprint {
    font-family: var(--mono);
    line-height: 15px;
    overflow-wrap: anywhere;
}
/* data table */
#data {
    font-family: var(--ff);
    border-collapse: collapse;
    width: 100%;
    table-layout: fixed;
}
#data td, #data th {
    padding: 8px;
}
#data td:first-child,
#update td:first-child {
    width: 215px;   /* the same column of the labels in all the tables */
    white-space: nowrap;
}
#data th {
    padding-top: 12px;
    padding-bottom: 12px;
    text-align: left;
}
/* RANGE */
.slider {
    -webkit-appearance: none;
    width: 133px;
    height: 10px;
    border-radius: 100px;
    background: linear-gradient(to right, var(--surface3) 50%, var(--accent) 50%);
    box-shadow: var(--press);
    outline: none;
}
.slider::-webkit-slider-thumb {
    -webkit-appearance: none;
    appearance: none;
    width: 16px;
    height: 16px;
    border-radius: 50%;
    background: var(--accent-fill);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, .28), 0 1px 2px rgba(0, 0, 0, .25);
    cursor: pointer;
}
.slider::-moz-range-thumb {
    width: 16px;
    height: 16px;
    border: 0;
    border-radius: 50%;
    background: var(--accent-fill);
    box-shadow: inset 0 1px 0 rgba(255, 255, 255, .28), 0 1px 2px rgba(0, 0, 0, .25);
    cursor: pointer;
}
.slider:focus-visible {
    outline: 2px solid var(--focus);
    outline-offset: 2px;
}
/* ----- styles wifi ----- */
.w1 {
    text-align: left;
    font: 600 12px/17px var(--ff);
    color: var(--ink);
}
.w2 {
    font: 400 11px/5px var(--ff);
    color: var(--ink3);
}
.w2 span {
    vertical-align: middle;
}
#center_tb {
    border-collapse: collapse;
    width: 100%;
    table-layout: fixed;
    text-align: left;
}
#center_tb > tbody > tr > td:first-child {
    width: 0;
    padding: 0;
}
td.w1,
td.w2[align] {
    white-space: nowrap;
}
td.w2:not([align]) {
    line-height: 15px;
    width: 300px;   /* the note wraps and does not stretch the column of the inputs */
}
/* the Save buttons start under the inputs, not in the middle of the column */
#content td[align="center"] {
    text-align: left;
}
/* wifi_ntw table */
#wifi_ntw {
    font: 400 12px/5px var(--ff);
    border-collapse: collapse;
    width: 100%;
    table-layout: fixed;
    text-align: left;
}
#wifi_ntw td {
    border-bottom: 1px solid var(--line);
    padding: 3px 8px;
    line-height: 15px;
    overflow-wrap: anywhere;
}
#wifi_ntw tr:hover td {
    background-color: var(--surface2);
}
#wifi_ntw th {
    text-align: left;
    font: 500 13px/15px var(--ff);
    color: var(--ink3);
    vertical-align: bottom;
}
#wifi_ntw tr {
    border-bottom: 1px solid var(--line);
}
/* icon which copies the name of the network into the form */
#wifi_ntw td:first-child div {
    display: flex;
    align-items: center;
}
#wifi_ntw a {
    flex: none;
    padding: 3px 6px 3px 0;
    color: var(--ink3);
}
#wifi_ntw a:hover {
    color: var(--ink);
}
#wifi_ntw a.done {
    color: var(--ok);
}
#wifi_ntw .ico {
    display: block;
    width: 14px;
    height: 14px;
    margin: 0;
}
[data-act="scan"] {
    margin-top: 14px;   /* space between the list and the button */
}
#wifi_ntw img {
    width: 19px;
    height: 12px;
}
#main-wifi-signal img {
    vertical-align: middle;
    margin-right: 4px;
}
/* ----- styles auth ----- */
.pa1 {
    text-align: left;
    font: 400 11px/5px var(--ff);
    color: var(--ink3);
}
.pa2 {
    text-align: left;
    font: 500 12px/17px var(--mono);
    color: var(--ink);
}
.pa3 {
    text-align: left;
    font: 600 12px/17px var(--ff);
    color: var(--ink);
}
.toggle-password {
    position: relative;
    cursor: pointer;
}
.toggle-password .ico {
    position: absolute;
    top: 50%;
    right: 4px;
    width: 16px;
    height: 16px;
    margin: 0;
    transform: translateY(-50%);
    color: var(--ink2);
}
.toggle-password .slash {
    display: none;
}
.toggle-password.on .slash {
    display: inline;
}
/* tick / cross: the passwords match / do not match */
#pass_match {
    color: var(--crit);
}
#pass_match.ok {
    color: var(--ok);
}
#pass_match .ico {
    width: 18px;
    height: 18px;
    margin: 0 0 0 6px;
    vertical-align: middle;
    stroke-width: 2.4;
}
#pass_match .yes,
#pass_match.ok .no {
    display: none;
}
#pass_match.ok .yes {
    display: inline;
}
/* more air between the rows of the forms (authentication, Wi-Fi) */
#auth_tb td,
#wificfg_tb td,
#center_tb table:not(#wifi_ntw) td {
    padding: 5px 2px;
}
.password-container {
    display: flex;
    align-items: center;
}
#auth_password.reveal {
    -webkit-text-security: none;
}
#auth_password {
    -webkit-text-security: disc;
}
/* ----- styles system ----- */
.ps1 {
    text-align: left;
    font: 400 11px/5px var(--ff);
    color: var(--ink3);
}
.ps2 {
    text-align: left;
    font: 400 12px/5px var(--mono);
    color: var(--ink);
}
.ps3 {
    text-align: left;
    font: 600 12px/17px var(--ff);
    color: var(--ink);
}
/* update table */
#update {
    font-family: var(--ff);
    border-collapse: collapse;
    width: 100%;
    table-layout: fixed;
}
#update td, #update th {
    padding: 8px;
}
#update th {
    padding-top: 12px;
    padding-bottom: 12px;
    text-align: left;
}
.underlined-text {
    text-decoration: underline var(--line2);
    color: var(--ink);
    cursor: pointer;
}
/* progress bar */
.progress-container {
    width: 30%;
    background-color: var(--surface3);
    border-radius: 100px;
    box-shadow: var(--press);
    overflow: hidden;
}
.progress-bar {
    width: 0px;
    height: 15px;
    background-color: var(--bar);
    text-align: center;
    font: 500 11px/15px var(--mono);
    color: var(--ink);
    padding-left: 3px;
}
/* advanced cam cfg, advanced wifi cfg */
.content,
.content_wifi {
    display: none;
}

/* ----- RESPONSIVE: narrow windows, tablets and phones - one column ----- */
@media (max-width: 1000px) {
    .layout {
        flex-direction: column;
        align-items: stretch;
        gap: 20px;
        margin: 12px 4px 32px;
    }
    .side {
        position: static;
        flex: none;
        max-width: 600px;
    }
    #logo {
        margin-left: 4px;
    }
    /* the actions of the camera move to the header, next to the logo */
    .actions {
        position: absolute;
        top: 14px;
        right: 12px;
        height: auto;
        margin: 0;
        padding: 0;
        border: 0;
    }
    #cfg_bar .actions li {
        padding: 0;
    }
    .actions a {
        padding: 8px;
    }
    .actions .ico {
        width: 22px;
        height: 22px;
        margin: 0;
    }
    #content,
    #cfg_bar #links {
        padding-left: 0;
    }
}
/* ----- RESPONSIVE: phones ----- */
@media (max-width: 600px) {
    #logo {
        height: 28px;
    }
    .actions {
        top: 11px;
        right: 8px;
    }
    .p1 {
        font-size: 16px;
        margin: 10px 0;
    }
    /* the tabs wrap to two lines */
    #cfg_bar #links {
        margin-left: -8px;
    }
    #cfg_bar #links li {
        padding: 4px 8px 12px;
        font-size: 15px;
    }
    /* forms: the label above its control */
    #content table:not(#wifi_ntw),
    #content :not(#wifi_ntw) > tbody,
    #content :not(#wifi_ntw) > tbody > tr,
    #content :not(#wifi_ntw) > tbody > tr > td {
        display: block;
        width: auto !important;
    }
    #content td[align] {
        text-align: left;
    }
    #content td:empty:not([style]),
    #data td[style] + td[style] {
        display: none;
    }
    .pc1, .pc2, .ps1, .ps2, .pa1, .pa2, td.w2 {
        line-height: 16px;
    }
    #data td,
    #update td {
        padding: 3px 0 8px;
    }
    #data td:first-child,
    #update td:first-child {
        padding: 8px 0 0;
    }
    /* controls big enough for a finger; 14 px text keeps iOS from zooming into a focused field */
    input[type=text],
    input[type=password],
    select {
        height: 28px;
        font-size: 14px;
    }
    select {
        height: 26px;
    }
    #content [class^="btn"] {
        height: 30px;
        max-width: 100%;
    }
    .switch {
        margin: 3px 0;
    }
    .progress-container {
        width: 70%;
    }
    #wifi_ntw th {
        font-size: 11px;
    }
    #wifi_ntw td {
        padding: 5px 4px 5px 0;
    }
    /* footer: one item under another */
    #botton,
    #botton tbody,
    #botton tr,
    #botton td {
        display: block;
    }
    #botton td {
        padding: 6px 8px;
        line-height: 26px;
    }
    #botton p {
        margin: 0;
    }
}
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char scripts_js[] PROGMEM = R"rawliteral(
/*
 * Prusa Connect ESP32 cam - web UI
 *
 * No dependencies; everything is served from the ESP32 flash and works offline.
 * The HTML describes the behaviour with data attributes, this file only interprets them:
 *
 *   data-bind="key"   show the value of json_input[key] (checkbox state, input/select value or text)
 *   data-on="key"     show "On" / "Off" for json_input[key]
 *   data-bar="key"    progress bar, json_input[key] is a percentage
 *   data-set="url"    on change send the new value to url + value
 *   data-say          show the firmware response to the user
 *   data-act="name"   on click run ACTIONS[name]
 */
'use strict';

const byId = (id) => document.getElementById(id);
const all = (selector) => document.querySelectorAll(selector);
const isOn = (value) => value === true || value === 'true';   /* firmware sends bool as true/false or "true"/"" */
const notify = (message) => alert(message);                   /* the single place where the user is notified */

/* ---------- communication with the firmware ---------- */

function getText(url, timeout) {
	if (!timeout) {
		return fetch(url).then((response) => response.text());
	}
	const controller = new AbortController();
	const timer = setTimeout(() => controller.abort(), timeout);
	return fetch(url, { signal: controller.signal })
		.then((response) => response.text())
		.finally(() => clearTimeout(timer));
}

/* read the state of the camera and fill it into everything that is currently on the page */
async function loadData() {
	let data;
	try {
		data = JSON.parse(await getText('json_input', 5000));
	} catch (error) {
		console.log('json_input: timeout or error');
		return;
	}
	const value = (key) => (data[key] == null ? '' : data[key]);

	document.title = data.mdns;
	all('[data-bind]').forEach((el) => {
		if (el.type == 'checkbox') {
			el.checked = isOn(data[el.dataset.bind]);
		} else if (el.matches('input, select')) {
			el.value = value(el.dataset.bind);
		} else {
			el.textContent = value(el.dataset.bind);
		}
	});
	all('[data-on]').forEach((el) => {
		el.textContent = isOn(data[el.dataset.on]) ? 'On' : 'Off';
	});
	all('[data-bar]').forEach((el) => {
		el.style.width = el.textContent = value(el.dataset.bar) + '%';
	});

	/* only the resolutions supported by the camera module, bit N = framesize N */
	all('#framesizeid option').forEach((option) => {
		option.hidden = option.disabled = !(data.framesizes & (1 << option.value));
	});
	/* resolutions of the stream: smaller than the photo, or the same (255) */
	all('#stream_framesizeid option').forEach((option) => {
		option.hidden = option.disabled = (option.value != 255) && (option.value == data.framesize || !(data.stream_framesizes & (1 << option.value)));
	});
	if (byId('stream_framesizeid') && data.stream_framesize == data.framesize) {
		byId('stream_framesizeid').value = 255;
	}
	all('.cam_full_cfg').forEach((row) => {
		row.style.display = isOn(data.cam_full_cfg) ? '' : 'none';
	});
	byId('light-icon').classList.toggle('on', isOn(data.led));
	setIcon('main-wifi-signal', wifiIcon(data.rssi), 19, 12);
	paintSliders();
}

function setIcon(parentId, src, width, height) {
	const parent = byId(parentId);
	if (!parent) {
		return;
	}
	const img = parent.querySelector('img') || parent.appendChild(document.createElement('img'));
	img.src = src;
	if (width) {
		img.width = width;
		img.height = height;
	}
}

function wifiIcon(rssi) {
	rssi = Number(rssi);
	const level = (rssi == 0) ? 0 : (rssi <= -70) ? 1 : (rssi <= -60) ? 2 : (rssi <= -50) ? 3 : 4;
	return 'wifi-icon-' + level + '.svg';
}

/* send one value to the firmware and refresh the page from its new state */
async function sendValue(el, value) {
	const response = await getText(el.dataset.set + encodeURIComponent(value));
	if (el.hasAttribute('data-say')) {
		notify(response);
	}
	await loadData();
}

/* ---------- pages ---------- */

async function loadPage(link) {
	const content = byId('content');
	content.innerHTML = await getText(link.getAttribute('href'));
	all('#links a, #botton a').forEach((item) => item.classList.toggle('active', item == link));
	if (byId('wifi_ntw')) {
		setTimeout(loadWifiTable, 500);
	}
	validatePasswords();
	if (content.querySelector('[data-bind]')) {
		await loadData();
	}
}

function paintSlider(slider) {
	const percent = (slider.value - slider.min) / (slider.max - slider.min) * 100;
	slider.style.background = 'linear-gradient(to right, var(--accent) ' + percent + '%, var(--surface3) ' + percent + '%)';
}

function paintSliders() {
	all('.slider').forEach(paintSlider);
}

/* ---------- Wi-Fi page ---------- */

const COPY_ICON = '<svg class="ico" viewBox="0 0 24 24"><path d="M9 9h11v11H9z"/><path d="M5 15H4V4h11v1"/></svg>';

function copyText(text) {
	if (navigator.clipboard) {
		navigator.clipboard.writeText(text).catch(() => {});
		return;
	}
	/* the camera is served over plain http, where the clipboard API is not available */
	const area = document.body.appendChild(document.createElement('textarea'));
	area.style.cssText = 'position: fixed; opacity: 0;';
	area.value = text;
	area.select();
	document.execCommand('copy');
	area.remove();
}

async function loadWifiTable() {
	const table = byId('wifi_ntw');
	if (!table) {
		return;
	}
	while (table.rows.length > 1) {
		table.deleteRow(1);
	}
	let networks;
	try {
		networks = JSON.parse(await getText('json_wifi', 15000));
	} catch (error) {
		console.log('json_wifi: timeout or error');
		return;
	}
	networks.forEach((network, i) => {
		const row = table.insertRow();
		const name = row.insertCell().appendChild(document.createElement('div'));
		const copy = name.appendChild(document.createElement('a'));
		copy.href = '#';
		copy.title = 'Copy the name and use it in the form below';
		copy.dataset.act = 'ssid';
		copy.dataset.ssid = network.ssid;
		copy.innerHTML = COPY_ICON;
		name.appendChild(document.createElement('span')).textContent = network.ssid;
		const signal = row.insertCell().appendChild(document.createElement('div'));
		signal.id = 'wifi-icon-' + i;
		signal.style.cssText = 'display: flex; align-items: center;';
		signal.textContent = network.rssi_percentage + '% / ' + network.rssi + 'dBm';
		const img = signal.insertBefore(document.createElement('img'), signal.firstChild);
		img.src = wifiIcon(network.rssi);
		row.insertCell().textContent = network.channel;
		row.insertCell().textContent = network.encryption;
	});
}

/* ---------- authentication page ---------- */

function validatePasswords() {
	const password = byId('auth_password');
	if (!password) {
		return;
	}
	const match = password.value === byId('auth_password_confirm').value;
	byId('pass_match').classList.toggle('ok', match);   /* tick or cross next to the passwords */
	document.querySelector('.btn_save_a').disabled = !match;
}

/* ---------- firmware update (system page) ---------- */

let updating = false;      /* an update is running, its progress is polled */
let requestDone = false;   /* the request which starts the update has been answered */
let pollTimer = 0;

function setUpdateStatus(text) {
	if (byId('status')) {
		byId('status').innerText = text;
	}
}

function setUpdateProgress(text, width) {
	const bar = byId('myProgressBar');
	if (bar) {
		bar.textContent = text;
		if (width) {
			bar.style.width = width;
		}
	}
}

function startPolling() {
	updating = true;
	clearInterval(pollTimer);
	pollTimer = setInterval(pollUpdate, 800);
}

function stopPolling() {
	updating = false;
	clearInterval(pollTimer);
}

async function pollUpdate() {
	if (!updating) {
		return;
	}
	try {
		const response = await fetch('/UpdateProcessing');
		if (!response.ok) {
			throw new Error('Failed to fetch progress');
		}
		const data = await response.json();
		if (!updating) {
			return;   /* another poll has already finished the update */
		}
		setUpdateProgress(data.processed_percent + '%', data.processed_percent + '%');
		setUpdateStatus(data.message);
		/* the upload of the file can start later than the first check of the status */
		if (!data.updating && requestDone) {
			stopPolling();
			notify('Operation done. Please reboot MCU.');
		}
	} catch (error) {
		console.error('Error:', error);
		setUpdateProgress('Error');
		clearInterval(pollTimer);
	}
}

async function uploadFirmware() {
	const file = byId('firmwareInput').files[0];
	if (!file) {
		setUpdateStatus('No file selected');
		return;
	}
	notify('Started updating...');
	await getText('set_firmware_size?size=' + file.size);
	setUpdateStatus('Updating...');
	requestDone = false;
	startPolling();
	const body = new FormData();
	body.append('firmware', file);
	try {
		const response = await fetch('/upload', { method: 'POST', body: body });
		const text = await response.text();
		requestDone = true;
		if (!response.ok) {
			stopPolling();
			notify('Error message: ' + text);
			return;
		}
		const error = JSON.parse(text).errorMessage;
		pollUpdate();
		if (error) {
			notify('Error message: ' + error);
		}
	} catch (error) {
		console.error('Error:', error);
		requestDone = true;
		stopPolling();
	}
}

/* ---------- actions of the buttons: data-act="name" ---------- */

const ACTIONS = {
	/* call an action of the firmware: data-url, optional data-msg and data-reload="delay in ms" */
	run(el) {
		if (el.dataset.msg) {
			notify(el.dataset.msg);
		}
		fetch(el.dataset.url).then((response) => {
			if (response.status == 200 && el.dataset.reload) {
				/* Refresh Snapshot: the photo task captures the photo up to ~1 s after the request */
				setTimeout(() => streaming ? loadData() : location.reload(), Number(el.dataset.reload));
			}
		}).catch(() => {});
	},

	open(el) {
		window.open(el.dataset.url);
	},

	reload() {
		location.reload();
	},

	/* start / stop the stream in place of the photo */
	async stream() {
		if (streaming) {
			stopStream(true);
			return;
		}
		await pollPhoto();
		if (cameraStream) {
			notify('The stream is already open in another window');
			return;
		}
		streaming = true;
		streamSeen = false;
		streamStart = Date.now();
		byId('stream_btn').textContent = 'Stop stream';
		byId('photo_label').textContent = 'Live stream:';
		byId('photo_info').textContent = 'connecting...';
		byId('photo').src = 'stream.mjpg?t=' + streamStart;
	},

	/* Save button of a single text field: data-from="id of the input" */
	save(el) {
		return sendValue(el, byId(el.dataset.from).value);
	},

	/* Save button of a form: data-url and data-fields="parameter=id of the input,..." */
	async form(el) {
		const query = el.dataset.fields.split(',').map((field) => {
			const [name, id] = field.split('=');
			return name + '=' + encodeURIComponent(byId(id).value);
		}).join('&');
		notify(await getText(el.dataset.url + '?' + query));
		await loadData();
	},

	collapse(el) {
		const content = el.parentElement.nextElementSibling;
		el.classList.toggle('active');
		content.style.display = (getComputedStyle(content).display == 'block') ? 'none' : 'block';
	},

	/* enlarge the snapshot over the whole window / return it back */
	zoom(el) {
		el.classList.toggle('zoomed');
	},

	/* show / hide the password in the field next to the icon */
	eye(el) {
		const input = el.previousElementSibling;
		const show = input.type == 'password';
		input.type = show ? 'text' : 'password';
		input.classList.toggle('reveal', show);
		el.classList.toggle('on', show);   /* the icon is crossed out while the password is visible */
	},

	/* icon in the list of the networks: copy the name and fill it into the form */
	ssid(el) {
		copyText(el.dataset.ssid);
		byId('wifi_ssid_id').value = el.dataset.ssid;
		byId('wifi_pass_id').focus();
		el.classList.add('done');
		setTimeout(() => el.classList.remove('done'), 1500);
	},

	async scan() {
		notify(await getText('wifi_scan?'));
		await loadData();
		setTimeout(loadWifiTable, 8000);   /* the scan takes several seconds */
	},

	async check() {
		notify('Connecting to server... Please wait several seconds');
		notify(await getText('/check_web_ota_update'));
		await loadData();
	},

	upload: uploadFirmware,

	/* switch between the light and the dark theme and remember the choice in this browser */
	theme() {
		const root = document.documentElement;
		root.dataset.theme = (root.dataset.theme == 'dark') ? 'light' : 'dark';
		try {
			localStorage.theme = root.dataset.theme;
		} catch (error) {}
	},

	async cloud() {
		notify('Started updating from cloud.');
		await getText('web_ota_update?update=true');
		requestDone = true;
		startPolling();
	}
};

/* ---------- events ---------- */

document.addEventListener('click', (event) => {
	const el = event.target.closest('[data-act], a');
	if (!el) {
		return;
	}
	if (el.dataset.act) {
		event.preventDefault();
		ACTIONS[el.dataset.act](el);
	} else if (!el.target) {
		/* tabs and the pages in the footer are loaded into the content, external links have target="_blank" */
		event.preventDefault();
		loadPage(el);
	}
});

document.addEventListener('keydown', (event) => {
	if (event.key == 'Escape') {
		byId('photo').classList.remove('zoomed');
	}
});

document.addEventListener('change', (event) => {
	const el = event.target;
	if (el.dataset.set) {
		sendValue(el, (el.type == 'checkbox') ? el.checked : el.value);
	}
});

document.addEventListener('input', (event) => {
	if (event.target.classList.contains('slider')) {
		paintSlider(event.target);
	}
	if (event.target.type == 'password' || event.target.classList.contains('reveal')) {
		validatePasswords();
	}
});

/* ---------- photo and stream ---------- */

let photoId = 0;            /* photo on the page, 0 = none */
let streaming = false;      /* the stream is shown in place of the photo */
let streamSeen = false;     /* the camera has confirmed the stream */
let streamStart = 0;
let cameraStream = false;   /* the camera sends the stream, here or in another window */

/* a new photo is shown without reloading the page */
async function pollPhoto() {
	let status;
	try {
		status = JSON.parse(await getText('status', 5000));
	} catch (error) {
		console.log('status: timeout or error');
		return;
	}
	cameraStream = status.stream;
	const photo = byId('photo');
	if (streaming) {
		if (status.stream) {
			streamSeen = true;
			byId('photo_info').textContent = (photo.naturalWidth ? photo.naturalWidth + 'x' + photo.naturalHeight + ', ' : '') + status.fps + ' fps';
		} else if (streamSeen || Date.now() - streamStart > 10000) {
			stopStream(false);   /* e.g. restart of the camera, the browser does not report the end of the stream */
		}
	} else if (status.photo_id && status.photo_id != photoId) {
		photoId = status.photo_id;
		photo.src = 'saved-photo.jpg?id=' + photoId;
		byId('photo_label').textContent = 'Photo taken:';
		byId('photo_info').textContent = new Date(Date.now() - status.photo_age).toLocaleTimeString();
	}
}

/* back to the photo, the camera takes a new one after the end of the stream */
function stopStream(request) {
	streaming = false;
	photoId = 0;
	byId('stream_btn').textContent = 'Start stream';
	byId('photo').src = 'saved-photo.jpg?t=' + Date.now();
	if (request) {
		getText('stream_stop').catch(() => {});   /* Safari does not close the stream with the new address of the image */
	}
	pollPhoto();
}

byId('photo').addEventListener('error', () => {
	if (streaming) {
		stopStream(false);
		notify('The stream is not available');
	} else {
		photoId = 0;   /* the photo is not available during the capture, try it again */
	}
});

async function pollLoop() {
	if (!document.hidden && !updating) {
		await pollPhoto();
	}
	setTimeout(pollLoop, 2000);
}

loadPage(document.querySelector('#links a'));
pollLoop();
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char license_html[] PROGMEM = R"rawliteral(
<center><p>The software for device falls under the <a href="https://www.gnu.org/licenses/gpl-3.0.html" target="_blank" rel="noopener">GPL-3.0 license terms</a>. To read the license terms please visit <a href="https://www.gnu.org/licenses/gpl-3.0.html" target="_blank" rel="noopener">this page</a>.</p></center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char gtac_html[] PROGMEM = R"rawliteral(
<center><p>To read the General Terms and Conditions, please visit <a href="https://www.prusa3d.com/page/general-terms-and-conditions_231236/" target="_blank" rel="noopener">this page</a>.</p></center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char privacypolicy_html[] PROGMEM = R"rawliteral(
<center><p>To read the Privacy Policy, please visit <a href="https://www.prusa3d.com/en/page/privacy-policy_231258/" target="_blank" rel="noopener">this page</a>.</p></center>
)rawliteral";

/* ------------------------------------------------------------------------------------------------------------ */
const char cookies_html[] PROGMEM = R"rawliteral(
<center><p>To read the Cookie policy, please visit <a href="https://www.prusa3d.com/en/page/privacy-policy_231258/" target="_blank" rel="noopener">this page</a>.</p></center>
)rawliteral";

/* EOF  */
