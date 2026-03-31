/**
 * @file uhpe_web_server.c
 * @brief UHPEngine Web Server Implementation
 * @version 1.0.0
 */

#include <stdio.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_spiffs.h"

#include "uhpe_web_server.h"
#include "uhpe_rest_api.h"
#include "uhpe_config.h"
#include "uhpe_types.h"

static const char *TAG = "WEB_SERVER";
static httpd_handle_t g_httpd_handle = NULL;
static bool g_running = false;

static esp_err_t web_server_index_handler(httpd_req_t *req);
static esp_err_t web_server_api_handler(httpd_req_t *req);
static esp_err_t web_server_status_handler(httpd_req_t *req);
static esp_err_t web_server_chip_db_handler(httpd_req_t *req);
static esp_err_t web_server_static_handler(httpd_req_t *req);

static const char *INDEX_HTML = 
"<!DOCTYPE html>"
"<html lang=\"en\">"
"<head>"
"    <meta charset=\"UTF-8\">"
"    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
"    <title>UHPEngine</title>"
"    <style>"
"        :root {"
"            --bg-primary: #0d1117;"
"            --bg-secondary: #161b22;"
"            --bg-tertiary: #21262d;"
"            --text-primary: #c9d1d9;"
"            --text-secondary: #8b949e;"
"            --accent: #238636;"
"            --accent-hover: #2ea043;"
"            --danger: #f85149;"
"            --warning: #d29922;"
"            --info: #58a6ff;"
"        }"
"        * { margin: 0; padding: 0; box-sizing: border-box; }"
"        body {"
"            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Helvetica, Arial, sans-serif;"
"            background: var(--bg-primary);"
"            color: var(--text-primary);"
"            min-height: 100vh;"
"        }"
"        .header {"
"            background: var(--bg-secondary);"
"            border-bottom: 1px solid var(--bg-tertiary);"
"            padding: 1rem 2rem;"
"            display: flex;"
"            justify-content: space-between;"
"            align-items: center;"
"        }"
"        .header h1 { font-size: 1.5rem; color: var(--info); }"
"        .status-indicator {"
"            display: flex;"
"            align-items: center;"
"            gap: 0.5rem;"
"        }"
"        .status-dot {"
"            width: 10px;"
"            height: 10px;"
"            border-radius: 50%;"
"            background: var(--accent);"
"        }"
"        .status-dot.error { background: var(--danger); }"
"        .status-dot.warning { background: var(--warning); }"
"        .container { max-width: 1400px; margin: 0 auto; padding: 2rem; }"
"        .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(350px, 1fr)); gap: 1.5rem; }"
"        .card {"
"            background: var(--bg-secondary);"
"            border: 1px solid var(--bg-tertiary);"
"            border-radius: 6px;"
"            padding: 1.5rem;"
"        }"
"        .card h2 { font-size: 1.1rem; margin-bottom: 1rem; color: var(--text-primary); }"
"        .form-group { margin-bottom: 1rem; }"
"        .form-group label { display: block; margin-bottom: 0.5rem; color: var(--text-secondary); font-size: 0.9rem; }"
"        .form-group select, .form-group input {"
"            width: 100%;"
"            padding: 0.5rem;"
"            background: var(--bg-tertiary);"
"            border: 1px solid var(--bg-tertiary);"
"            border-radius: 4px;"
"            color: var(--text-primary);"
"            font-size: 0.9rem;"
"        }"
"        .form-group select:focus, .form-group input:focus {"
"            outline: none;"
"            border-color: var(--info);"
"        }"
"        .btn {"
"            padding: 0.6rem 1.2rem;"
"            border: none;"
"            border-radius: 4px;"
"            font-size: 0.9rem;"
"            cursor: pointer;"
"            transition: background 0.2s;"
"        }"
"        .btn-primary { background: var(--accent); color: white; }"
"        .btn-primary:hover { background: var(--accent-hover); }"
"        .btn-danger { background: var(--danger); color: white; }"
"        .btn-secondary { background: var(--bg-tertiary); color: var(--text-primary); }"
"        .stats { display: grid; grid-template-columns: repeat(3, 1fr); gap: 1rem; margin-bottom: 1.5rem; }"
"        .stat { text-align: center; padding: 1rem; background: var(--bg-tertiary); border-radius: 4px; }"
"        .stat-value { font-size: 1.5rem; font-weight: bold; color: var(--info); }"
"        .stat-label { font-size: 0.8rem; color: var(--text-secondary); margin-top: 0.25rem; }"
"        .log { background: var(--bg-primary); border-radius: 4px; padding: 1rem; max-height: 200px; overflow-y: auto; font-family: monospace; font-size: 0.8rem; }"
"        .log-entry { padding: 0.25rem 0; border-bottom: 1px solid var(--bg-secondary); }"
"        .log-entry.error { color: var(--danger); }"
"        .log-entry.success { color: var(--accent); }"
"        .progress { height: 4px; background: var(--bg-tertiary); border-radius: 2px; overflow: hidden; }"
"        .progress-bar { height: 100%; background: var(--accent); transition: width 0.3s; }"
"    </style>"
"</head>"
"<body>"
"    <div class=\"header\">"
"        <h1>UHPEngine</h1>"
"        <div class=\"status-indicator\">"
"            <div class=\"status-dot\" id=\"statusDot\"></div>"
"            <span id=\"statusText\">Initializing...</span>"
"        </div>"
"    </div>"
"    <div class=\"container\">"
"        <div class=\"stats\">"
"            <div class=\"stat\"><div class=\"stat-value\" id=\"voltage\">--</div><div class=\"stat-label\">VCC (mV)</div></div>"
"            <div class=\"stat\"><div class=\"stat-value\" id=\"current\">--</div><div class=\"stat-label\">Current (mA)</div></div>"
"            <div class=\"stat\"><div class=\"stat-value\" id=\"uptime\">--</div><div class=\"stat-label\">Uptime</div></div>"
"        </div>"
"        <div class=\"grid\">"
"            <div class=\"card\">"
"                <h2>Chip Operations</h2>"
"                <div class=\"form-group\">"
"                    <label>Chip Selection</label>"
"                    <select id=\"chipSelect\">"
"                        <option value=\"\">Select Chip...</option>"
"                    </select>"
"                </div>"
"                <div class=\"form-group\">"
"                    <label>File</label>"
"                    <input type=\"file\" id=\"firmwareFile\" accept=\".bin,.hex\">"
"                </div>"
"                <div class=\"progress\" id=\"progressContainer\" style=\"display:none; margin-bottom:1rem;\">"
"                    <div class=\"progress-bar\" id=\"progressBar\" style=\"width:0%\"></div>"
"                </div>"
"                <div style=\"display:flex; gap:0.5rem;\">"
"                    <button class=\"btn btn-primary\" id=\"btnDetect\">Detect</button>"
"                    <button class=\"btn btn-primary\" id=\"btnRead\">Read</button>"
"                    <button class=\"btn btn-danger\" id=\"btnWrite\">Write</button>"
"                    <button class=\"btn btn-secondary\" id=\"btnErase\">Erase</button>"
"                </div>"
"            </div>"
"            <div class=\"card\">"
"                <h2>Target Control</h2>"
"                <div class=\"form-group\">"
"                    <label>Voltage (mV)</label>"
"                    <input type=\"number\" id=\"voltageInput\" value=\"3300\" min=\"1200\" max=\"5500\" step=\"100\">"
"                </div>"
"                <div class=\"form-group\">"
"                    <label>Protocol</label>"
"                    <select id=\"protocolSelect\">"
"                        <option value=\"0\">SPI</option>"
"                        <option value=\"1\">I2C</option>"
"                        <option value=\"2\">JTAG</option>"
"                        <option value=\"3\">SWD</option>"
"                    </select>"
"                </div>"
"                <div style=\"display:flex; gap:0.5rem;\">"
"                    <button class=\"btn btn-primary\" id=\"btnPowerOn\">Power On</button>"
"                    <button class=\"btn btn-danger\" id=\"btnPowerOff\">Power Off</button>"
"                    <button class=\"btn btn-secondary\" id=\"btnReset\">Reset</button>"
"                </div>"
"            </div>"
"            <div class=\"card\">"
"                <h2>System Status</h2>"
"                <div id=\"systemInfo\" style=\"font-size:0.9rem; color:var(--text-secondary);\">"
"                    <p>RP2350: <span id=\"rp2350Status\">--</span></p>"
"                    <p>Firmware: <span id=\"firmwareVersion\">--</span></p>"
"                    <p>Heap: <span id=\"heapSize\">--</span></p>"
"                </div>"
"            </div>"
"            <div class=\"card\">"
"                <h2>Operation Log</h2>"
"                <div class=\"log\" id=\"logContainer\">"
"                    <div class=\"log-entry\">System initialized</div>"
"                </div>"
"            </div>"
"        </div>"
"    </div>"
"    <script>"
"        const API_BASE = '/api';"
"        const ws = new WebSocket('ws://' + window.location.host + ':81');"
"        let statusInterval;"
"        ws.onopen = () => console.log('WebSocket connected');"
"        ws.onclose = () => { console.log('WebSocket disconnected'); statusInterval && clearInterval(statusInterval); };"
"        ws.onmessage = (e) => { try { const d = JSON.parse(e.data); if(d.type==='log') addLog(d.msg, d.level); } catch{} };"
"        function addLog(msg, level) {"
"            const c = document.getElementById('logContainer');"
"            const e = document.createElement('div');"
"            e.className = 'log-entry' + (level ? ' '+level : '');"
"            e.textContent = '[' + new Date().toLocaleTimeString() + '] ' + msg;"
"            c.appendChild(e);"
"            c.scrollTop = c.scrollHeight;"
"        }"
"        async function api(endpoint, method='GET', body=null) {"
"            const r = await fetch(API_BASE + endpoint, { method, headers: body ? {'Content-Type':'application/json'} : {}, body: body ? JSON.stringify(body) : null });"
"            return r.json();"
"        }"
"        async function updateStatus() {"
"            try {"
"                const s = await api('/status');"
"                document.getElementById('voltage').textContent = s.vcc_mv || '--';"
"                document.getElementById('current').textContent = s.current_ma || '--';"
"                document.getElementById('uptime').textContent = s.uptime_seconds ? formatUptime(s.uptime_seconds) : '--';"
"                document.getElementById('rp2350Status').textContent = s.rp2350_connected ? 'Connected' : 'Disconnected';"
"                document.getElementById('firmwareVersion').textContent = s.firmware_version || '--';"
"                document.getElementById('statusText').textContent = s.status_text || 'Ready';"
"                const dot = document.getElementById('statusDot');"
"                dot.className = 'status-dot' + (s.status >= 6 ? ' error' : s.status >= 2 ? ' warning' : '');"
"            } catch(e) { addLog('Status update failed', 'error'); }"
"        }"
"        function formatUptime(s) { const h=Math.floor(s/3600),m=Math.floor((s%3600)/60); return h+':'+(m+'').padStart(2,'0'); }"
"        document.getElementById('btnDetect').onclick = async () => { addLog('Detecting chip...'); const r=await api('/chip/detect'); addLog(r.error || 'Chip: ' + (r.chip?.name || 'None'), r.error ? 'error' : 'success'); };"
"        document.getElementById('btnPowerOn').onclick = async () => { const v=document.getElementById('voltageInput').value; const r=await api('/power', 'POST', {voltage: parseInt(v)}); addLog(r.error || 'Power on at '+v+'mV', r.error?'error':'success'); };"
"        document.getElementById('btnPowerOff').onclick = async () => { const r=await api('/power', 'POST', {voltage:0}); addLog(r.error || 'Power off', r.error?'error':'success'); };"
"        document.getElementById('btnReset').onclick = async () => { addLog('Resetting target...'); await api('/target/reset', 'POST'); addLog('Target reset', 'success'); };"
"        async function loadChips() { const chips = await api('/chips'); const sel = document.getElementById('chipSelect'); chips.forEach(c => { const o = document.createElement('option'); o.value = c.id; o.textContent = c.name; sel.appendChild(o); }); }"
"        loadChips();"
"        updateStatus();"
"        statusInterval = setInterval(updateStatus, 2000);"
"    </script>"
"</body>"
"</html>";

static esp_err_t web_server_index_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
    return ESP_OK;
}

static esp_err_t web_server_api_handler(httpd_req_t *req)
{
    char buf[128];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    
    if (ret <= 0) {
        return ESP_FAIL;
    }
    buf[ret] = '\0';
    
    const char *uri = req->uri;
    
    if (strstr(uri, "/api/status")) {
        return uhpe_rest_api_status(req);
    } else if (strstr(uri, "/api/chip/detect")) {
        return uhpe_rest_api_chip_detect(req);
    } else if (strstr(uri, "/api/chips")) {
        return uhpe_rest_api_chip_list(req);
    } else if (strstr(uri, "/api/power")) {
        return req->method == HTTP_POST ? uhpe_rest_api_power(req, buf) : ESP_ERR_METHOD_NOT_SUPPORTED;
    } else if (strstr(uri, "/api/target/reset")) {
        return req->method == HTTP_POST ? uhpe_rest_api_target_reset(req) : ESP_ERR_METHOD_NOT_SUPPORTED;
    } else if (strstr(uri, "/api/flash/read")) {
        return uhpe_rest_api_flash_read(req);
    } else if (strstr(uri, "/api/flash/write")) {
        return req->method == HTTP_POST ? uhpe_rest_api_flash_write(req, buf) : ESP_ERR_METHOD_NOT_SUPPORTED;
    }
    
    httpd_resp_set_status(req, "404 Not Found");
    httpd_resp_send(req, "{\"error\":\"Not found\"}", -1);
    return ESP_OK;
}

esp_err_t uhpe_web_server_start(void)
{
    if (g_running) {
        return ESP_OK;
    }
    
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = UHPE_WEB_SERVER_PORT;
    config.stack_size = WEB_SERVER_STACK_SIZE;
    config.max_uri_handlers = 16;
    config.max_open_sockets = WEB_SERVER_MAX_CONNECTIONS;
    
    ESP_LOGI(TAG, "Starting web server on port %d", config.server_port);
    
    esp_err_t ret = httpd_start(&g_httpd_handle, &config);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start web server: %s", esp_err_to_name(ret));
        return ret;
    }
    
    httpd_register_uri_handler(g_httpd_handle, &(httpd_uri_t){
        .uri = "/",
        .method = HTTP_GET,
        .handler = web_server_index_handler,
        .user_ctx = NULL
    });
    
    httpd_register_uri_handler(g_httpd_handle, &(httpd_uri_t){
        .uri = "/api/*",
        .method = HTTP_GET,
        .handler = web_server_api_handler,
        .user_ctx = NULL
    });
    
    httpd_register_uri_handler(g_httpd_handle, &(httpd_uri_t){
        .uri = "/api/*",
        .method = HTTP_POST,
        .handler = web_server_api_handler,
        .user_ctx = NULL
    });
    
    g_running = true;
    ESP_LOGI(TAG, "Web server started");
    
    return ESP_OK;
}

esp_err_t uhpe_web_server_stop(void)
{
    if (!g_running || !g_httpd_handle) {
        return ESP_OK;
    }
    
    esp_err_t ret = httpd_stop(g_httpd_handle);
    if (ret == ESP_OK) {
        g_httpd_handle = NULL;
        g_running = false;
    }
    
    return ret;
}

bool uhpe_web_server_is_running(void)
{
    return g_running;
}

esp_err_t uhpe_web_server_register_handlers(void)
{
    return ESP_OK;
}
