#pragma once
static const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Air Quality Monitor</title><style>
:root{color-scheme:dark;--panel:#111e29;--line:#21394a;--text:#e7f2f7;--muted:#91a9b5;--cyan:#42d3c8;--red:#ff6b6b}*{box-sizing:border-box}body{margin:0;font:15px system-ui,sans-serif;background:linear-gradient(135deg,#071016,#102330);color:var(--text)}main{max-width:1100px;margin:auto;padding:24px}h1{margin:0;font-size:clamp(1.8rem,5vw,3rem)}header{display:flex;justify-content:space-between;align-items:center;margin-bottom:22px}.pill{padding:7px 12px;border:1px solid var(--line);border-radius:99px;color:var(--cyan)}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(190px,1fr));gap:12px}.card,.chart{background:#111e29dd;border:1px solid var(--line);border-radius:14px;padding:16px;box-shadow:0 12px 30px #0004}.label{color:var(--muted);font-size:.82rem;text-transform:uppercase;letter-spacing:.08em}.value{font-size:1.8rem;margin-top:5px}.chart{margin-top:12px}canvas{width:100%;height:280px}.health{margin-top:12px;display:grid;grid-template-columns:repeat(auto-fit,minmax(210px,1fr));gap:8px;color:var(--muted)}.fault{color:var(--red)}small{color:var(--muted)}</style></head><body><main><header><div><h1>Air Quality Monitor</h1><small id="host">Loading…</small><br><small id="last-updated">Last updated: waiting for sample</small><br><small id="air-quality-status"></small></div><div class="pill" id="status">Connecting</div></header><section class="grid" id="cards"></section><section class="chart"><div class="label">Live sensor history (this browser session)</div><div id="graph-legend" style="display:flex;flex-wrap:wrap;gap:6px 16px"></div><canvas id="graph" role="img" aria-label="Overlaid sensor metric history"></canvas><small id="graph-summary"></small></section><section class="card health" id="health"></section></main><script>
const host=document.querySelector('#host'), indicator=document.querySelector('#status'), cards=document.querySelector('#cards'), health=document.querySelector('#health'), graph=document.querySelector('#graph'); const samples=[],colors=['#42d3c8','#f5bd50','#a987ff','#ff7c94','#74cf71','#72b7ff'],fields=[['temperature_c','Temperature','°C'],['humidity_pct','Humidity','%'],['pressure_hpa','Pressure','hPa'],['gas_resistance_kohm','Gas resistance','kΩ'],['iaq','Indoor air quality','IAQ'],['eco2_ppm','CO₂ equivalent','ppm']];const fmt=(v,d=1)=>v==null?'—':Number(v).toFixed(d);
document.querySelector('#graph-legend').innerHTML = fields.map(([, label], index) =>
    `<small style="color:${colors[index]}">${label}</small>`).join('');
let previousCount = 0;
let previousUptime = 0;
function render(d){
document.querySelector('#firmware-version').textContent='Firmware '+(d.device.firmware_version||'unknown')+(d.device.firmware_trial?' (trial)':'');
const age=d.sensor.sample_age_ms;
document.querySelector('#last-updated').textContent = Number.isFinite(age) && d.sensor.sample_count
    ? 'Last updated: ' + new Date(Date.now() - age).toLocaleString()
    : 'Last updated: waiting for sample';
const bsec = d.sensor.bsec_status;
document.querySelector('#air-quality-status').textContent =
    bsec === 'disabled' ? 'IAQ and eCO₂ require a BSEC-enabled firmware build.' :
    bsec === 'initialization_failed' ? 'BSEC initialization failed. Check the serial log.' :
    bsec === 'ready' && (d.sensor.iaq == null || d.sensor.eco2_ppm == null) ? 'Waiting for BSEC readings.' :
    d.sensor.iaq_accuracy === 0 ? 'BSEC is stabilizing. IAQ and eCO₂ are provisional.' :
    Number.isInteger(d.sensor.iaq_accuracy) ? 'BSEC accuracy: ' + d.sensor.iaq_accuracy + '/3' : '';
host.textContent=`${d.device.hostname}.local • ${d.wifi.ip}`;indicator.textContent=d.sensor.valid?'Live':'Fault';cards.innerHTML=fields.map((f,i)=>`<article class="card"><div class="label" style="color:${colors[i]}">${f[1]}</div><div class="value">${fmt(d.sensor[f[0]],f[0].includes('pressure')?1:2)} <small>${f[2]}</small></div></article>`).join('')+`<article class="card"><div class="label">Wi-Fi</div><div class="value">${d.wifi.rssi_dbm} <small>dBm</small></div><small>Channel ${d.wifi.channel}</small></article>`;health.innerHTML=`<span>Uptime: ${Math.floor(d.system.uptime_s/3600)}h ${Math.floor(d.system.uptime_s%3600/60)}m</span><span>Heap: ${Math.round(d.system.free_heap_bytes/1024)} / ${Math.round(d.system.heap_size_bytes/1024)} KiB free</span><span>CPU: ${d.system.cpu_mhz} MHz • loop ${d.system.loop_load_pct}%</span><span>Chip temp: ${fmt(d.system.internal_temperature_c)} °C</span><span>Sensor supply: ${d.sensor.supply_voltage_v==null?'not instrumented':fmt(d.sensor.supply_voltage_v,2)+' V'}</span><span class="${d.faults.length?'fault':''}">Faults: ${d.faults.join(', ')||'none'}</span>`;
const count = d.sensor.sample_count;
if (d.system.uptime_s < previousUptime || count < previousCount) {
    samples.length = 0;
    previousCount = 0;
}
previousUptime = d.system.uptime_s;
if (d.sensor.valid && count > previousCount) {
    previousCount = count;
    const values = Object.fromEntries(fields.map(([key]) => [key, d.sensor[key]]));
    if (d.sensor.iaq_accuracy === 0) {
        values.iaq = null;
        values.eco2_ppm = null;
    }
    samples.push({time: Date.now() - (age ?? 0), values});
    if (samples.length > 120) samples.shift();
}
draw();
}
function draw() {
    const ratio = devicePixelRatio || 1;
    const width = graph.clientWidth;
    const height = graph.clientHeight;
    graph.width = width * ratio;
    graph.height = height * ratio;
    const ctx = graph.getContext('2d');
    ctx.scale(ratio, ratio);
    const summary = document.querySelector('#graph-summary');
    summary.textContent = samples.length
        ? `${samples.length} sensor ${samples.length === 1 ? 'sample' : 'samples'} · Each metric has its own scale`
        : 'Waiting for sensor samples.';
    if (!samples.length) return;

    const firstTime = samples[0].time;
    const span = samples.at(-1).time - firstTime;
    ctx.strokeStyle = '#21394a';
    for (let row = 0; row < 5; row++) {
        const y = 12 + row * (height - 24) / 4;
        ctx.beginPath();
        ctx.moveTo(12, y);
        ctx.lineTo(width - 12, y);
        ctx.stroke();
    }

    fields.forEach(([key], index) => {
        const values = samples.map(sample => sample.values[key]).filter(Number.isFinite);
        if (!values.length) return;
        const min = Math.min(...values);
        const range = Math.max(...values) - min;
        const points = [];
        let connected = false;
        ctx.strokeStyle = ctx.fillStyle = colors[index];
        ctx.lineWidth = 2;
        ctx.beginPath();
        for (const sample of samples) {
            const value = sample.values[key];
            if (!Number.isFinite(value)) {
                connected = false;
                continue;
            }
            const x = 12 + (span > 0 ? (sample.time - firstTime) / span : 0.5) * (width - 24);
            const y = 12 + (range > 0 ? 1 - (value - min) / range : 0.5) * (height - 24);
            if (connected) ctx.lineTo(x, y);
            else ctx.moveTo(x, y);
            connected = true;
            points.push([x, y]);
        }
        ctx.setLineDash(range ? [] : [4, 4]);
        ctx.stroke();
        ctx.setLineDash([]);
        for (const [x, y] of points) {
            ctx.beginPath();
            ctx.arc(x, y, 2, 0, Math.PI * 2);
            ctx.fill();
        }
    });
}
async function update(){try{const r=await fetch('/api/status',{cache:'no-store'});if(!r.ok)throw Error(r.status);render(await r.json())}catch(e){indicator.textContent='Offline'}}setInterval(update,3000);addEventListener('resize',draw);update();
const firmwareVersion=document.createElement('small');firmwareVersion.id='firmware-version';document.querySelector('header > div').append(document.createElement('br'),firmwareVersion);const updateButton=document.createElement('button');updateButton.type='button';updateButton.textContent='Update firmware';updateButton.addEventListener('click',()=>location.assign('/update'));document.querySelector('main').append(updateButton);
</script></body></html>)HTML";

