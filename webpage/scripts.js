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
