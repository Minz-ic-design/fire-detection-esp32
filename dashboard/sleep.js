/* Configuration is desired until the actual device acknowledges its id. */
let sleepDirty = false, sleepLoaded = false, laptopOffset = 420;
const sleepEl = id => document.getElementById(id);
const asTime = minute => String(Math.floor(minute / 60)).padStart(2, '0') + ':' + String(minute % 60).padStart(2, '0');
const asMinute = text => { const [h, m] = text.split(':').map(Number); return h * 60 + m; };
sleepEl('sleep-form').addEventListener('input', () => { sleepDirty = true; });

function setDeviceBadge(kind, icon, label, detail) {
  sleepEl('kit-badge').dataset.kind = kind;
  for (const [id, text] of [['kit-icon', icon], ['kit-label', label], ['kit-detail', detail]]) {
    if (sleepEl(id).textContent !== text) sleepEl(id).textContent = text;
  }
  return kind;
}

function renderDeviceStatus(snapshot) {
  const device = snapshot.sleep?.device;
  const last = snapshot.records.at(-1);
  const fresh = snapshot.online && snapshot.age_s !== null && snapshot.age_s < 15 && last?.source === 'esp32';
  if (!snapshot.online) return setDeviceBadge('offline', '!', 'MQTT Disconnected', 'Cannot distinguish deep sleep from network loss; waiting for MQTT reconnect.');
  const sleepReport = device?.source === 'esp32' && device.state === 'sleeping';
  const newerTelemetry = Number.isFinite(snapshot.telemetry_received_at) &&
    snapshot.telemetry_received_at > device?.received_at + 4;
  if (sleepReport && !(fresh && (newerTelemetry || device.retained))) {
    if (fresh) return setDeviceBadge('entering', '◌', 'Entering Deep Sleep', 'Device reported sleep entry. Waiting for telemetry stream to stop.');
    return setDeviceBadge('sleeping', '☾', 'Last Status: Sleeping', 'Device reported deep-sleep entry before stopping transmission; no newer samples.');
  }
  if (fresh) {
    const cause = {2: 'Flame D33', 3: 'MQ-2 D32'}[device?.wake_cause];
    const justWoke = cause && device.state === 'awake' && last.ts < 60000 && !device.retained;
    return setDeviceBadge('awake', '☀', justWoke ? 'Woke Up · ' + (device.wake_cause === 3 ? 'D32' : 'D33') : 'Device Active',
      'Receiving live telemetry · ' + snapshot.age_s.toFixed(1) + ' s ago.' + (cause ? ' Wakeup source: ' + cause + '.' : ''));
  }
  return setDeviceBadge('unknown', '?', 'Status Unknown', 'No recent telemetry and no sleep notification; cannot confirm deep sleep.');
}

function renderSleep(data, deviceFresh, last) {
  if (!data) return;
  const {desired, device} = data;
  laptopOffset = data.laptop_utc_offset_min;
  const wall = new Date((data.laptop_epoch_s + laptopOffset * 60) * 1000).toISOString().slice(0, 19).replace('T', ' ');
  sleepEl('laptop-clock').textContent = 'Host time: ' + wall + ' · UTC' + (laptopOffset >= 0 ? '+' : '') + laptopOffset / 60;
  if (!sleepLoaded || !sleepDirty) {
    sleepEl('sleep-enabled').checked = desired.enabled;
    sleepEl('sleep-start').value = asTime(desired.start_min);
    sleepEl('sleep-end').value = asTime(desired.end_min);
    sleepEl('sleep-quiet').value = desired.quiet_s;
    sleepLoaded = true;
  }
  let status;
  if (!device) status = 'Awaiting device acknowledgement. Schedule is saved on host.';
  else if (!device.supported) status = 'Current firmware does not enable scheduled sleep; flash esp32-scheduled.';
  else {
    status = deviceFresh ? 'Device is active.' : device.state === 'sleeping'
      ? 'Last device report indicated deep-sleep entry; no live data.'
      : 'No recent data from device; sleep vs. disconnect cannot be confirmed.';
    status += device.config_id === desired.id ? ' Saved schedule acknowledged by device.' : ' Updated schedule pending device delivery.';
    status += device.clock_synced ? ' Host clock synchronized.' : ' Clock not synced: scheduled sleep inhibited.';
    status += device.gas_wake ? ' Wakeup sources: Flame D33 and Gas D32.' : ' Wakeup source: Flame D33.';
    const causes = {2: 'Flame D33', 3: 'MQ-2 D32', 4: 'timer'};
    if (causes[device.wake_cause]) status += ' Last wakeup cause: ' + causes[device.wake_cause] + '.';
    if (deviceFresh && device.enabled) {
      const minute = ((Math.floor(data.laptop_epoch_s / 60) + device.utc_offset_min) % 1440 + 1440) % 1440;
      const inside = device.start_min < device.end_min
        ? minute >= device.start_min && minute < device.end_min
        : minute >= device.start_min || minute < device.end_min;
      if (!inside) status += ' Outside sleep window.';
      else if (last?.climate_ok === false) status += ' Sleep held: SHT30 reading invalid.';
      else if (last?.gas_ready === false) status += ' Sleep held: MQ-2 within 180 s stabilization period.';
      else if (last?.state !== 0) status += ' Sleep held: state must return to Normal before quiet countdown starts.';
      else status += ' Waiting for ' + device.quiet_s + ' s continuous Normal state with inactive wakeup pins.';
    }
  }
  sleepEl('sleep-device').textContent = status;
}

sleepEl('sleep-form').addEventListener('submit', async event => {
  event.preventDefault();
  const button = sleepEl('sleep-save');
  button.disabled = true;
  try {
    const body = {
      enabled: sleepEl('sleep-enabled').checked,
      start_min: asMinute(sleepEl('sleep-start').value),
      end_min: asMinute(sleepEl('sleep-end').value),
      quiet_s: Number(sleepEl('sleep-quiet').value),
      utc_offset_min: laptopOffset
    };
    const response = await fetch('/api/sleep-config', {
      method: 'POST', headers: {'Content-Type': 'application/json'}, body: JSON.stringify(body)
    });
    const result = await response.json();
    if (!response.ok) throw Error(result.error || 'Failed to save schedule');
    sleepDirty = false;
    sleepEl('sleep-result').textContent = 'Saved on host. Check device acknowledgement below; if sleeping, wait for sensor wake or reset.';
  } catch (error) {
    sleepEl('sleep-result').textContent = error.message;
  } finally { button.disabled = false; }
});
