#include "app_webserver.h"
#include <string.h>
#include <stdlib.h>
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "lwip/sockets.h"
#include "lwip/dns.h"
#include "cJSON.h"             // Cần thêm component json vào CMakeLists.txt nếu chưa có
#include "app_nvs.h"
#include "app_config.h"
#include "lwip/inet.h" 

static const char *TAG = "APP_WEB";
static httpd_handle_t s_server = NULL;
static int s_dns_socket = -1;

// ============================================================================
// 1. FRONTEND: HTML / CSS / JS (Nhúng trực tiếp để tối ưu)
// ============================================================================
/* Giao diện gồm: 
   - Tab 1: Cài đặt WiFi (Scan & Nhập Pass)
   - Tab 2: Cài đặt Server (User, Key)
   - Tab 3: Cài đặt Interval (Thời gian gửi)
*/
// [FILE: app_webserver.c]


// 1. FRONTEND: MODERN UI (ENGLISH) - CUSTOM MODAL & TOAST
// ============================================================================
static const char *INDEX_HTML = 
"<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width, initial-scale=1'>"
"<title>" WEB_CAPTIVE_DOMAIN "</title>" // (Tự động lấy farm-setup.com)
"<style>"
":root { --primary: #4361ee; --success: #2ec4b6; --danger: #e63946; --bg: #f8f9fa; --card-bg: #ffffff; --text: #2b2d42; }"
"body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif; margin: 0; padding: 20px; background: var(--bg); color: var(--text); }"
".container { max-width: 480px; margin: 0 auto; }"
".card { background: var(--card-bg); border-radius: 16px; box-shadow: 0 4px 20px rgba(0,0,0,0.05); padding: 24px; margin-bottom: 20px; transition: transform 0.2s; }"
".card:hover { transform: translateY(-2px); }"
"h2 { margin-top: 0; color: var(--primary); font-size: 1.2rem; border-bottom: 2px solid #edf2f4; padding-bottom: 12px; margin-bottom: 20px; }"
"label { display: block; margin-bottom: 6px; font-weight: 600; font-size: 0.9rem; color: #555; }"
"input, select { width: 100%; padding: 12px; margin-bottom: 16px; border: 1px solid #dee2e6; border-radius: 8px; box-sizing: border-box; font-size: 16px; transition: border 0.3s; }"
"input:focus, select:focus { border-color: var(--primary); outline: none; }"
"button { width: 100%; padding: 14px; border: none; border-radius: 10px; font-size: 16px; font-weight: 600; cursor: pointer; transition: 0.2s; color: white; background: var(--primary); box-shadow: 0 4px 10px rgba(67, 97, 238, 0.3); }"
"button:active { transform: scale(0.98); }"
"button:disabled { background: #cbd5e1; cursor: wait; box-shadow: none; }"
"button.scan { background: #3f37c9; margin-bottom: 15px; }"
"button.reboot { background: var(--danger); box-shadow: 0 4px 10px rgba(230, 57, 70, 0.3); }"
".note { font-size: 0.8rem; color: #8d99ae; margin-top: -10px; margin-bottom: 15px; font-style: italic; }"

/* --- TOAST NOTIFICATION --- */
"#toast { visibility: hidden; min-width: 250px; background-color: #333; color: #fff; text-align: center; border-radius: 50px; padding: 16px; position: fixed; z-index: 1; left: 50%; bottom: 30px; transform: translateX(-50%); font-size: 14px; box-shadow: 0 5px 15px rgba(0,0,0,0.3); opacity: 0; transition: opacity 0.5s, bottom 0.5s; }"
"#toast.show { visibility: visible; opacity: 1; bottom: 50px; }"

/* --- MODAL (POPUP) --- */
".modal { display: none; position: fixed; z-index: 100; left: 0; top: 0; width: 100%; height: 100%; background-color: rgba(0,0,0,0.5); align-items: center; justify-content: center; backdrop-filter: blur(3px); }"
".modal-content { background-color: #fff; padding: 30px; border-radius: 16px; text-align: center; width: 80%; max-width: 350px; box-shadow: 0 10px 30px rgba(0,0,0,0.2); animation: popIn 0.3s; }"
"@keyframes popIn { from {transform: scale(0.8); opacity: 0;} to {transform: scale(1); opacity: 1;} }"
".modal-buttons { display: flex; gap: 10px; margin-top: 20px; }"
".btn-cancel { background: #95a5a6; color: white; }"
".btn-confirm { background: var(--danger); color: white; }"

/* --- SPINNER --- */
".spinner { display: inline-block; width: 20px; height: 20px; border: 3px solid rgba(255,255,255,.3); border-radius: 50%; border-top-color: #fff; animation: spin 1s ease-in-out infinite; margin-right: 10px; vertical-align: middle; }"
"@keyframes spin { to { transform: rotate(360deg); } }"
"</style></head><body>"

"<div class='container'>"

"<div class='card'>"
"<h2>1. WiFi Settings</h2>"
"<button id='btn_scan' class='scan' onclick='scanWifi()'>Scan Networks</button>"
"<select id='ssid_list' onchange='selectWifi()'><option value=''>-- Select WiFi --</option></select>"
"<label>Network Name (SSID)</label>"
"<input type='text' id='ssid_manual' placeholder='Enter SSID'>"
"<label>Password</label>"
"<input type='password' id='wifi_pass' placeholder='Enter Password'>"
"<button onclick='saveWifi()'>Save WiFi Configuration</button>"
"</div>"

"<div class='card'>"
"<h2>2. Cloud Server (Adafruit IO)</h2>"
"<label>AIO Username</label>"
"<input type='text' id='aio_user' placeholder='e.g., quangppm'>"
"<label>AIO Key</label>"
"<input type='password' id='aio_key' placeholder='Active Key (aio_...)'>"
"<button onclick='saveCloud()'>Save Cloud Credentials</button>"
"</div>"

"<div class='card'>"
"<h2>3. Data Interval</h2>"
"<label>Send Interval (milliseconds)</label>"
"<input type='number' id='interval' placeholder='Default: 15000' min='15000'>"
"<div class='note'>* Minimum allowed is 15000ms (15 seconds).</div>"
"<button onclick='saveInterval()'>Update Interval</button>"
"</div>"

"<div class='card'>"
"<button class='reboot' onclick='confirmReboot()'>Finish & Reboot Device</button>"
"</div>"

"</div>"

""
"<div id='toast'>Saved Successfully!</div>"

""
"<div id='myModal' class='modal'>"
"  <div class='modal-content'>"
"    <h3 style='margin-top:0'>Confirm Reboot?</h3>"
"    <p>Device will restart and apply new settings.</p>"
"    <div class='modal-buttons'>"
"      <button class='btn-cancel' onclick='closeModal()'>Cancel</button>"
"      <button class='btn-confirm' onclick='doReboot()'>Yes, Reboot</button>"
"    </div>"
"  </div>"
"</div>"

"<script>"
"function showToast(msg) {"
"  var x = document.getElementById('toast');"
"  x.innerText = msg;"
"  x.className = 'show';"
"  setTimeout(function(){ x.className = x.className.replace('show', ''); }, 3000);"
"}"

"function closeModal() { document.getElementById('myModal').style.display = 'none'; }"
"function confirmReboot() { document.getElementById('myModal').style.display = 'flex'; }"

"function post(url, data, successMsg) {"
"  fetch(url, {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(data)})"
"  .then(r => { if(r.ok) { showToast(successMsg); } else { showToast('Error saving data!'); } })"
"  .catch(e => showToast('Connection failed!'));"
"}"

"function scanWifi() {"
"  var btn = document.getElementById('btn_scan');"
"  var lst = document.getElementById('ssid_list');"
"  var orgText = btn.innerText;"
"  btn.disabled = true; "
"  btn.innerHTML = '<div class=\"spinner\"></div>Scanning...';"
"  lst.innerHTML = '<option>Searching...</option>';"
"  "
"  fetch('/api/scan')"
"  .then(r => r.json())"
"  .then(data => {"
"    lst.innerHTML = '<option value=\"\">-- Select Found WiFi --</option>';"
"    data.forEach(ssid => {"
"       var opt = document.createElement('option');"
"       opt.value = ssid; opt.innerText = ssid;"
"       lst.appendChild(opt);"
"    });"
"    btn.disabled = false; btn.innerText = orgText;"
"    showToast('Scan Completed!');"
"  })"
"  .catch(e => {"
"    btn.disabled = false; btn.innerText = orgText;"
"    lst.innerHTML = '<option value=\"\">Scan Failed</option>';"
"    showToast('Scan Failed. Try again.');"
"  });"
"}"

"function selectWifi() {"
"   var lst = document.getElementById('ssid_list');"
"   var box = document.getElementById('ssid_manual');"
"   if(lst.value) box.value = lst.value;"
"}"

"function saveWifi() {"
"  var s = document.getElementById('ssid_manual').value;"
"  var p = document.getElementById('wifi_pass').value;"
"  if(!s) { showToast('SSID is required!'); return; }"
"  post('/api/save_wifi', {ssid: s, pass: p}, 'WiFi Configuration Saved!');"
"}"

"function saveCloud() {"
"  var u = document.getElementById('aio_user').value;"
"  var k = document.getElementById('aio_key').value;"
"  if(!u || !k) { showToast('User & Key are required!'); return; }"
"  post('/api/save_cloud', {user: u, key: k}, 'Cloud Config Saved!');"
"}"

"function saveInterval() {"
"  var v = parseInt(document.getElementById('interval').value);"
"  if(!v) { showToast('Invalid Interval!'); return; }"
"  post('/api/save_interval', {interval: v}, 'Interval Updated!');"
"}"

"function doReboot() {"
"  closeModal();"
"  fetch('/api/reboot', {method:'POST'})"
"  .then(r => { document.body.innerHTML = '<h2 style=\"text-align:center;margin-top:50px\">Rebooting...<br>Please connect to new WiFi.</h2>'; })"
"  .catch(e => showToast('Reboot command failed'));"
"}"
"</script></body></html>";


// ============================================================================
// 2. API HANDLERS (BACKEND)
// ============================================================================

// --- GET /: Trả về trang HTML ---
static esp_err_t root_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

// [FILE: app_webserver.c]

// Hàm so sánh RSSI để sắp xếp (Sóng mạnh lên đầu)
static int compare_rssi(const void *a, const void *b) {
    const wifi_ap_record_t *ap1 = (const wifi_ap_record_t *)a;
    const wifi_ap_record_t *ap2 = (const wifi_ap_record_t *)b;
    return ap2->rssi - ap1->rssi; // Giảm dần
}

// --- GET /api/scan: Trả về JSON danh sách Wifi (Đã lọc & Sắp xếp) ---
static esp_err_t scan_get_handler(httpd_req_t *req) {
    // 1. Cấu hình Scan
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false, // Không hiện wifi ẩn để đỡ rối
        .scan_type = WIFI_SCAN_TYPE_ACTIVE
    };

    // Lưu ý: block=true sẽ làm treo CPU khoảng 1-2s, nhưng chấp nhận được ở mode config
    esp_err_t err = esp_wifi_scan_start(&scan_config, true);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wifi Scan Failed");
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }

    // 2. Lấy danh sách kết quả
    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    
    // Giới hạn tối đa 20 mạng để tránh tràn RAM khi tạo JSON
    if (ap_count > 10) ap_count = 10;

    wifi_ap_record_t *ap_list = (wifi_ap_record_t *)malloc(ap_count * sizeof(wifi_ap_record_t));
    if (!ap_list) {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_list));

    // 3. Sắp xếp theo độ mạnh sóng (RSSI)
    qsort(ap_list, ap_count, sizeof(wifi_ap_record_t), compare_rssi);

    // 4. Tạo JSON (Có lọc trùng lặp SSID)
    cJSON *root = cJSON_CreateArray();
    
    // Mảng đánh dấu các SSID đã thêm rồi (để lọc trùng)
    // Cách đơn giản: Duyệt lại mảng JSON đã tạo (hoặc dùng logic chuỗi)
    // Ở đây dùng cách đơn giản: chỉ add nếu tên khác tên thằng ngay trước đó 
    // (Do đã sort RSSI nên các node Mesh thường nằm gần nhau, nhưng không triệt để 100%. 
    // Muốn triệt để cần duyệt mảng phụ, nhưng tốn RAM).
    
    // Cách lọc triệt để hơn:
    for (int i = 0; i < ap_count; i++) {
        // Bỏ qua SSID rỗng
        if (strlen((char *)ap_list[i].ssid) == 0) continue;

        // Kiểm tra xem SSID này đã có trong JSON chưa
        bool is_duplicate = false;
        cJSON *item = NULL;
        cJSON_ArrayForEach(item, root) {
            if (strcmp(item->valuestring, (char *)ap_list[i].ssid) == 0) {
                is_duplicate = true;
                break;
            }
        }

        if (!is_duplicate) {
            cJSON_AddItemToArray(root, cJSON_CreateString((char *)ap_list[i].ssid));
        }
    }

    // 5. Gửi về Client
    char *json_str = cJSON_PrintUnformatted(root); // Dùng Unformatted cho gọn nhẹ
    if (json_str) {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, json_str, strlen(json_str));
        free(json_str);
    } else {
        httpd_resp_send_500(req);
    }

    // 6. Dọn dẹp
    cJSON_Delete(root);
    free(ap_list);
    
    // Quan trọng: Phải stop scan để giải phóng bộ nhớ driver
    // (Mặc dù block=true thường tự clear, nhưng gọi lại cho chắc nếu dùng non-blocking)
    
    return ESP_OK;
}
// --- POST /api/save_wifi ---
static esp_err_t save_wifi_handler(httpd_req_t *req) {
    char buf[256];
    int ret, remaining = req->content_len;
    
    if (remaining >= sizeof(buf)) remaining = sizeof(buf) - 1;
    if ((ret = httpd_req_recv(req, buf, remaining)) <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (root) {
        cJSON *ssid = cJSON_GetObjectItem(root, "ssid");
        cJSON *pass = cJSON_GetObjectItem(root, "pass");
        
        if (cJSON_IsString(ssid) && cJSON_IsString(pass)) {
            app_nvs_save_wifi(ssid->valuestring, pass->valuestring);
            ESP_LOGI(TAG, "Web Update WiFi: %s", ssid->valuestring);
            httpd_resp_sendstr(req, "OK");
        } else {
            httpd_resp_send_500(req);
        }
        cJSON_Delete(root);
    } else {
        httpd_resp_send_500(req);
    }
    return ESP_OK;
}

// --- POST /api/save_cloud ---
static esp_err_t save_cloud_handler(httpd_req_t *req) {
    char buf[256];
    int ret, remaining = req->content_len;
    if (remaining >= sizeof(buf)) remaining = sizeof(buf) - 1;
    if ((ret = httpd_req_recv(req, buf, remaining)) <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (root) {
        cJSON *user = cJSON_GetObjectItem(root, "user");
        cJSON *key  = cJSON_GetObjectItem(root, "key");
        
        if (cJSON_IsString(user) && cJSON_IsString(key)) {
            app_nvs_save_aio(user->valuestring, key->valuestring);
            ESP_LOGI(TAG, "Web Update Cloud: %s", user->valuestring);
            httpd_resp_sendstr(req, "OK");
        } else {
            httpd_resp_send_500(req);
        }
        cJSON_Delete(root);
    } else {
        httpd_resp_send_500(req);
    }
    return ESP_OK;
}

// --- POST /api/save_interval ---
static esp_err_t save_interval_handler(httpd_req_t *req) {
    char buf[128];
    int ret, remaining = req->content_len;
    if (remaining >= sizeof(buf)) remaining = sizeof(buf) - 1;
    if ((ret = httpd_req_recv(req, buf, remaining)) <= 0) return ESP_FAIL;
    buf[ret] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (root) {
        cJSON *interval = cJSON_GetObjectItem(root, "interval");
        
        if (cJSON_IsNumber(interval)) {
            uint32_t val = (uint32_t)interval->valueint;
            
            // --- VALIDATION LOGIC ---
            if (val < 15000) {
                ESP_LOGW(TAG, "User input interval %lu < 15000. Forced to 15000.", val);
                val = 15000;
            }
            // ------------------------

            app_nvs_save_interval(val);
            httpd_resp_sendstr(req, "OK");
        } else {
            httpd_resp_send_500(req);
        }
        cJSON_Delete(root);
    } else {
        httpd_resp_send_500(req);
    }
    return ESP_OK;
}

// --- POST /api/reboot ---
static esp_err_t reboot_handler(httpd_req_t *req) {
    httpd_resp_sendstr(req, "Rebooting...");
    ESP_LOGW(TAG, "Web requested REBOOT.");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

// ============================================================================
// 3. DNS SERVER (CAPTIVE PORTAL LOGIC)
// ============================================================================
// DNS Server đơn giản: Trả về IP của chính ESP32 (SoftAP IP) cho mọi query
static void dns_server_task(void *pvParameters) {
    char buffer[512]; // Tăng buffer lên 512
    struct sockaddr_in addr;
    socklen_t addr_len = sizeof(addr);
    
    s_dns_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(53);
    
    bind(s_dns_socket, (struct sockaddr *)&server_addr, sizeof(server_addr));
    
    // --- [MỚI] CHUYỂN ĐỔI IP TỪ STRING SANG BYTE ---
    // Biến WEB_SERVER_IP ("192.168.4.1") thành struct in_addr
    struct in_addr ip_addr;
    inet_pton(AF_INET, WEB_SERVER_IP, &ip_addr);
    
    // Ép kiểu để lấy mảng byte (ví dụ: bytes[0]=192, bytes[1]=168...)
    uint8_t *ip_bytes = (uint8_t *)&ip_addr;
    
    ESP_LOGI(TAG, "DNS Server started. Redirecting all to: %s", WEB_SERVER_IP);

    while (1) {
        int len = recvfrom(s_dns_socket, buffer, sizeof(buffer), 0, (struct sockaddr *)&addr, &addr_len);
        if (len > 0) {
            // Transaction ID (2 bytes) - Giữ nguyên
            // Flags (2 bytes) -> Set QR=1 (Response), AA=1, RA=0, RCODE=0 -> 0x8400
            buffer[2] = 0x84; 
            buffer[3] = 0x00;
            
            // Counters
            buffer[6] = 0x00; buffer[7] = 0x01; // Answer RRs = 1
            buffer[8] = 0; buffer[9] = 0;       // Authority RRs = 0
            buffer[10] = 0; buffer[11] = 0;     // Additional RRs = 0
            
            // Nhảy qua phần Query Name để đến cuối packet
            int idx = 12;
            while(buffer[idx] != 0 && idx < len) {
                idx += buffer[idx] + 1;
            }
            idx += 1; // Null byte kết thúc tên miền
            idx += 4; // Bỏ qua QType và QClass (4 bytes)
            
            // --- BẮT ĐẦU GHI ANSWER (PHẢN HỒI) ---
            
            // 1. Name Pointer (Trỏ ngược về tên miền trong phần Query để tiết kiệm)
            buffer[idx++] = 0xC0; buffer[idx++] = 0x0C;
            
            // 2. Type: A (IPv4 Host) = 0x0001
            buffer[idx++] = 0x00; buffer[idx++] = 0x01;
            
            // 3. Class: IN (Internet) = 0x0001
            buffer[idx++] = 0x00; buffer[idx++] = 0x01;
            
            // 4. TTL (Time To Live): 60 giây
            buffer[idx++] = 0x00; buffer[idx++] = 0x00; buffer[idx++] = 0x00; buffer[idx++] = 0x3C;
            
            // 5. Data Length: 4 bytes (Độ dài IPv4)
            buffer[idx++] = 0x00; buffer[idx++] = 0x04;
            
            // 6. IP Address (Dùng giá trị đã convert từ App Config)
            // Lưu ý: inet_pton lưu theo Network Byte Order (Big Endian), 
            // nhưng buffer mảng byte cũng tuần tự nên ta copy thẳng.
            buffer[idx++] = ip_bytes[0]; // 192
            buffer[idx++] = ip_bytes[1]; // 168
            buffer[idx++] = ip_bytes[2]; // 4
            buffer[idx++] = ip_bytes[3]; // 1

            sendto(s_dns_socket, buffer, idx, 0, (struct sockaddr *)&addr, addr_len);
        }
        vTaskDelay(pdMS_TO_TICKS(10)); // Delay nhỏ để tránh chiếm CPU
    }
}

// ============================================================================
// 4. PUBLIC FUNCTIONS
// ============================================================================
void app_webserver_start(void) {
    // 1. Start HTTP Server
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 10;
    config.stack_size = 8192; // Tăng stack nếu xử lý JSON lớn

    if (httpd_start(&s_server, &config) == ESP_OK) {
        // Đăng ký URI Handler
        
        // GET / (Giao diện chính)
        httpd_uri_t root_uri = { .uri = "/", .method = HTTP_GET, .handler = root_get_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &root_uri);
        
        // Cần thêm handler cho captive portal check của Android/iOS (thường là /generate_204)
        // Nhưng DNS server trỏ hết về IP gốc nên request nào cũng vào root_get_handler nếu không tìm thấy.
        // Để chắc chắn, ta register wildcard hoặc dùng error handler, nhưng ở đây root là đủ.

        // API
        httpd_uri_t scan_uri = { .uri = "/api/scan", .method = HTTP_GET, .handler = scan_get_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &scan_uri);

        httpd_uri_t save_wifi_uri = { .uri = "/api/save_wifi", .method = HTTP_POST, .handler = save_wifi_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &save_wifi_uri);

        httpd_uri_t save_cloud_uri = { .uri = "/api/save_cloud", .method = HTTP_POST, .handler = save_cloud_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &save_cloud_uri);
        
        httpd_uri_t save_int_uri = { .uri = "/api/save_interval", .method = HTTP_POST, .handler = save_interval_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &save_int_uri);

        httpd_uri_t reboot_uri = { .uri = "/api/reboot", .method = HTTP_POST, .handler = reboot_handler, .user_ctx = NULL };
        httpd_register_uri_handler(s_server, &reboot_uri);

        ESP_LOGI(TAG, "Webserver Started on port 80");
    }

    // 2. Start DNS Server (cho Captive Portal)
    xTaskCreate(dns_server_task, "dns_server", 8192, NULL, 5, NULL);
}

void app_webserver_stop(void) {
    if (s_server) {
        httpd_stop(s_server);
        s_server = NULL;
    }
    if (s_dns_socket != -1) {
        close(s_dns_socket);
        s_dns_socket = -1;
    }
}