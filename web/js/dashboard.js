const $ = (id) => document.getElementById(id);
const svgns = "http://www.w3.org/2000/svg";

const labels = {
  edge:["Edge AI & Vision","Edge AI & Vision"], camera:["Camera Studio","Camera Studio"],
  vision:["AI Vision · Color Lab","AI Vision · Color Lab"],models:["Kho model","Model Manager"],
  bench:["Đo hiệu năng","AI Benchmark"],dataset:["Dataset Studio","Dataset Studio"],
  degraded: ["Đang dùng dự phòng", "Using fallback"], loop: ["Phát hiện vòng lặp DNS", "DNS loop detected"],
  cacheOnly: ["Có thể trả từ cache", "Cached responses available"],
  upstreamConfig: ["Cấu hình upstream DNS", "DNS upstream settings"], upstreamSource: ["Nguồn", "Source"],
  upstreamManual: ["Thủ công", "Manual"], upstreamPrimary: ["IPv4 chính", "Primary IPv4"],
  upstreamSecondary: ["IPv4 dự phòng", "Secondary IPv4"],
  emptyRuleHelp: ["Chưa có danh sách chặn. Nhập tệp trước khi dùng Hub để lọc DNS.", "No blocklist is loaded. Import a file before using the Hub for DNS filtering."],
  rollbackImport: ["Khôi phục danh sách văn bản", "Restore text blocklist"],
  compactBudget: ["Giới hạn tệp compact", "Compact file limit"], compactMode: ["Định dạng", "Index format"],
  memory_budget: ["Hub không còn đủ bộ nhớ an toàn để nhập tệp.", "The Hub has insufficient memory headroom for the import."],
  compact_not_active: ["Danh sách compact chưa được dùng.", "No compact index is active."],
  wifiLost: ["Mất Wi-Fi. DNS tạm ngừng phục vụ.", "Wi-Fi disconnected. The DNS service is temporarily unavailable."],
  dnsOn: ["AdBlock bật", "AdBlock on"], dnsOff: ["AdBlock tắt", "AdBlock off"],
  pauseLabel: ["Thời gian tạm dừng", "Pause duration"], pauseDNS: ["Tạm dừng", "Pause"],
  resumeDNS: ["Tiếp tục lọc", "Resume filtering"], inactive: ["Tạm ngừng", "Paused"],
  pausedFor: ["Thời gian tạm dừng còn lại", "Pause remaining"], dnsClients: ["Truy vấn theo IP", "Queries by client IP"],
  listener: ["Dịch vụ DNS", "DNS listener"], cacheUsage: ["Cache đang dùng", "Cache usage"], cacheMemory: ["Bộ nhớ cache", "Cache memory"],
  querySearch: ["Tìm truy vấn", "Search queries"], deviceIP: ["IP thiết bị", "Client IP"], timeRange: ["Khoảng thời gian", "Time range"],
  allClients: ["Mọi thiết bị", "All clients"], allTime: ["Tất cả", "All time"], lastFive: ["5 phút qua", "Last 5 minutes"],
  lastHour: ["1 giờ qua", "Last hour"], lastDay: ["24 giờ qua", "Last 24 hours"], logOff: ["Nhật ký DNS đang tắt.", "DNS logging is disabled."],
  importFile: ["Tệp danh sách chặn (.txt)", "Blocklist text file (.txt)"], replaceList: ["Thay danh sách", "Replace list"],
  importedRules: ["Quy tắc đã nhập", "Imported rules"], indexMemory: ["Bộ nhớ chỉ mục", "Index memory"],
  listPreview: ["Quy tắc nhập hiển thị", "Imported rules shown"], tooLarge: ["Tệp vượt giới hạn.", "File exceeds the limit."],
  request_too_large: ["Dữ liệu vượt giới hạn.", "Request exceeds the size limit."], rule_limit: ["Đã đạt giới hạn quy tắc.", "Rule capacity exceeded."],
  storage_error: ["Không thể ghi cấu hình.", "Unable to save configuration."], truncated: ["Cần TCP", "TCP required"],
  skip: ["Đến nội dung", "Skip to content"],
  overview: ["Tổng quan", "Overview"], dns: ["DNS AdBlock", "DNS AdBlock"],
  queries: ["Nhật ký DNS", "DNS query log"], blocks: ["Quản lý Blocklist", "Blocklist manager"],
  devices: ["Thiết bị LAN", "LAN devices"], wifi: ["Wi-Fi Analyzer", "Wi-Fi analyzer"],
  wol: ["Wake-on-LAN", "Wake-on-LAN"], monitor: ["Giám sát mạng", "Network monitor"],
  iot: ["IoT & MQTT", "IoT & MQTT"], robot: ["Giám sát robot", "Robotics monitor"],
  logs: ["Nhật ký hệ thống", "System logs"], storage: ["Lưu trữ", "Storage"],
  security: ["Bảo mật", "Security"], settings: ["Cài đặt", "Settings"],
  ota: ["Cập nhật Firmware", "Firmware update"], about: ["Giới thiệu", "About"],
  sim: ["Mô phỏng", "Simulation"], operations: ["Vận hành", "Operations"], network: ["Mạng", "Network"],
  system: ["Hệ thống", "System"], refresh: ["Làm mới", "Refresh"], retry: ["Thử lại", "Retry"],
  connectionError: ["Không đọc được dữ liệu từ Hub.", "Unable to read data from the Hub."],
  overviewNote: ["Kết nối, lưu lượng DNS và tài nguyên thiết bị.", "Connectivity, DNS traffic and device resources."],
  total: ["Tổng truy vấn", "Total queries"], blocked: ["Đã chặn", "Blocked queries"],
  blockRate: ["Tỷ lệ chặn", "Block rate"], deviceCount: ["Thiết bị LAN", "LAN devices"],
  totalNote: ["Truy vấn DNS đã nhận", "DNS queries received"], blockedNote: ["Theo quy tắc lọc", "Matched filter rules"],
  rateNote: ["Trên tổng truy vấn", "Of all queries"], detected: ["Thiết bị đã ghi nhận", "Devices recorded"],
  traffic: ["Lưu lượng DNS", "DNS traffic"], trafficNote: ["Truy vấn theo giờ, theo thời gian chạy của Hub", "Hourly queries on this Hub"],
  topDomains: ["Tên miền bị chặn", "Top blocked domains"], topNote: ["Theo số lượt chặn", "By query count"],
  resources: ["Tài nguyên thiết bị", "Device resources"], resourcesNote: ["ESP32-S3 · bộ nhớ và kết nối", "ESP32-S3 · memory and connectivity"],
  modules: ["Trạng thái module", "Module status"], modulesNote: ["Dịch vụ theo môi trường chạy", "Services in this runtime"],
  wifiState: ["Wi-Fi", "Wi-Fi"], upstream: ["Upstream DNS", "Upstream DNS"], awaiting_upstream:["Chờ phản hồi DNS","Awaiting DNS response"], latency: ["Độ trễ DNS", "DNS latency"],
  uptime: ["Thời gian chạy", "Uptime"], heap: ["Heap trống", "Free heap"], heapMin: ["Heap thấp nhất", "Minimum free heap"],
  psram: ["PSRAM trống", "Free PSRAM"], flash: ["Flash ứng dụng", "App flash"], rssi: ["Tín hiệu RSSI", "RSSI signal"],
  version: ["Firmware", "Firmware"], resetReason: ["Nguyên nhân reset", "Reset reason"],
  clock: ["Thời gian chạy", "Uptime"], state: ["Trạng thái", "State"], online: ["Kết nối", "Online"],
  offline: ["Mất kết nối", "Offline"], ap: ["Điểm truy cập", "Access point"], unknown: ["Không rõ", "Unknown"],
  active: ["Đang chạy", "Active"], simulated: ["Mô phỏng", "Simulated"],
  not_implemented: ["Chưa triển khai", "Not implemented"], empty: ["Chưa có dữ liệu.", "No data yet."],
  unavailableNote: ["Module này chưa có dữ liệu trong phiên bản hiện tại.", "This module has no data in this release."],
  titleSetup: ["Thiết lập quản trị", "Administrator setup"], titleLogin: ["Đăng nhập quản trị", "Administrator sign-in"],
  setupHelp: ["Tạo mật khẩu từ 12 đến 64 byte để mở bảng điều khiển.", "Create a password of 12 to 64 bytes to open the dashboard."],
  loginHelp: ["Nhập mật khẩu để tiếp tục phiên quản trị.", "Enter your password to continue."],
  password: ["Mật khẩu", "Password"], setup: ["Tạo mật khẩu", "Create password"], login: ["Đăng nhập", "Sign in"],
  normal: ["Bình thường", "Normal"], wifiDown: ["Mất Wi-Fi", "Wi-Fi offline"], upstreamDown: ["Lỗi upstream", "Upstream offline"],
  scenarios: ["Kịch bản mô phỏng", "Simulation scenarios"], scenarioNote: ["Tái hiện lỗi mạng và phục hồi tại localhost.", "Reproduce connectivity failures and recovery on localhost."],
  demoReset: ["Đặt lại dữ liệu demo", "Reset demo data"], recentQueries: ["Truy vấn gần đây", "Recent queries"],
  cacheHits: ["Cache hit", "Cache hits"], errors: ["Lỗi upstream", "Upstream errors"],
  dnsControls: ["Điều khiển DNS", "DNS controls"], simDNS: ["Gửi truy vấn thử qua bộ lọc mô phỏng.", "Send a test query through the simulated filter."],
  domain: ["Tên miền", "Domain"], type: ["Loại", "Type"], sendQuery: ["Gửi truy vấn", "Send query"],
  enableDNS: ["Bật lọc DNS", "Enable filtering"], disableDNS: ["Tắt lọc DNS", "Disable filtering"],
  clearCache: ["Xóa cache", "Clear cache"], rules: ["Quy tắc lọc theo tên miền", "Domain filter rules"],
  list: ["Danh sách", "List"], allow: ["Cho phép", "Allow"], deny: ["Chặn", "Deny"], built_in: ["Mặc định", "Built-in"],
  exact: ["Chính xác", "Exact"], suffix: ["Gồm tên miền con", "Including subdomains"], match: ["Khớp", "Match"],
  add: ["Thêm", "Add"], remove: ["Xóa", "Remove"], findDomain: ["Tìm tên miền", "Find domain"],
  allowed: ["Cho phép", "Allowed"], cached: ["Từ cache", "Cached"], upstream_error: ["Lỗi upstream", "Upstream error"],
  policy_changed: ["Quy tắc vừa đổi, cần thử lại", "Policy changed, retry"],
  result: ["Kết quả", "Result"], event: ["Sự kiện", "Event"], scan: ["Quét Wi-Fi", "Scan Wi-Fi"],
  selectNetwork: ["Chọn mạng", "Select network"], channel: ["Kênh", "Channel"], name: ["Tên", "Name"], sessionNote: ["Phiên quản trị có hiệu lực 30 phút.", "Administrator sessions expire after 30 minutes."],
  logout: ["Đăng xuất", "Sign out"], networkSettings: ["Cấu hình mạng", "Network configuration"],
  dhcp: ["IPv4 qua DHCP", "IPv4 via DHCP"], wifiPassword: ["Mật khẩu Wi-Fi mới", "New Wi-Fi password"],
  openWifi: ["Kết nối mạng Wi-Fi mở", "Connect to an open Wi-Fi network"],
  dnsLogging: ["Ghi nhật ký truy vấn DNS", "Log DNS queries"], save: ["Lưu cấu hình", "Save configuration"],
  factoryReset: ["Khôi phục gốc", "Factory reset"],
  confirmReset: ["Xóa cấu hình và mật khẩu quản trị của Hub?", "Erase this Hub’s configuration and administrator password?"],
  saved: ["Đã lưu cấu hình.", "Configuration saved."], done: ["Đã cập nhật.", "Updated."],
  wifiTrial: ["Hub sẽ khởi động lại để thử Wi-Fi. Kết nối lại mạng TOTET bằng cùng khóa và đăng nhập để xem IP mới.", "The Hub will restart to try Wi-Fi. Rejoin the TOTET network with the same key and sign in to see its new IP."],
  wifiRollback: ["Wi-Fi mới thất bại. Đã trở về cấu hình trước.", "New Wi-Fi failed. The previous configuration was restored."],
  wifiRecovery: ["AP khôi phục đang mở.", "The recovery AP is active."],
  wifiRetry: ["Đang chờ thử kết nối lại.", "Waiting to retry Wi-Fi."],
  wifiAssociation: ["Đang tìm mạng và xác thực Wi-Fi.", "Finding the network and authenticating Wi-Fi."],
  wifiLease: ["Wi-Fi đã kết nối, đang chờ DHCP.", "Wi-Fi associated, waiting for DHCP."],
  wifiHandoff: ["Wi-Fi đã có IP. Mở dashboard tại", "Wi-Fi has an IP. Open the dashboard at"],
  wifiReason: ["Mã mất kết nối", "Disconnect reason"],
  wifiAuthentication: ["Không hoàn tất xác thực Wi-Fi.", "Wi-Fi authentication did not complete."],
  wifiNotFound: ["Không tìm thấy mạng Wi-Fi tương thích.", "No compatible Wi-Fi network was found."],
  wifi_trial_in_progress: ["Đang kiểm tra cấu hình Wi-Fi trước đó.", "The previous Wi-Fi change is still being tested."],
  authentication_busy: ["Đang xử lý một lượt đăng nhập. Hãy đợi.", "Another sign-in is being processed. Please wait."],
  "dns-setup": ["Thiết lập DNS", "DNS Setup Assistant"],
  dnsAddress: ["Địa chỉ DNS của Hub", "Hub DNS address"],
  dnsClientEvidence: ["Đọc báo cáo DNS từ Windows", "Load Windows DNS report"],
  dnsClientUnknown: ["Chưa có báo cáo máy khách. Chạy DNS_CLIENT.ps1 ở chế độ Status.", "No client evidence. Run DNS_CLIENT.ps1 in Status mode."],
  dnsClientStale: ["Báo cáo đã cũ hoặc thuộc IP Hub khác. Chạy lại Status.", "Report is stale or uses a different Hub address. Run Status again."],
  dnsClientAway: ["Windows đang dùng DNS khác trong lần đo", "Windows used a different resolver in this check"],
  dnsClientHere: ["Windows đã gửi truy vấn mặc định tới Hub trong lần đo", "The Windows default probe used the Hub"],
  dnsClientInvalid: ["Không đọc được báo cáo DNS hợp lệ.", "Invalid DNS report."],
  dnsIpChanged: ["IPv4 của Hub đã đổi", "Hub IPv4 changed"],
  display: ["Smart Display Studio", "Smart Display Studio"],displayEffect:["Hiệu ứng","Effect"],
  displayBrightness:["Độ sáng","Brightness"],displaySpeed:["Tốc độ","Speed"],
  displayPower:["Bật đèn","LED power"],displayText:["Chữ chạy","Scrolling text"],
  displayMapping:["Gán phím","Key mapping"],displayOffline:["Chưa thấy SLAVE qua UART.","SLAVE is offline on UART."],
  displayAddFrame:["Thêm frame","Add frame"],displaySaveFrames:["Lưu playlist","Save playlist"],
  displayClearFrames:["Bỏ các frame nháp","Discard draft frames"],displayExport:["Xuất preset","Export preset"],
  displayImport:["Nhập preset","Import preset"],
  displaySimPreview:["Mô phỏng 32×8","32×8 simulation"],displayConfirmed:["Framebuffer SLAVE báo về","SLAVE framebuffer sample"],
  displayPreviewSource:["Nguồn xem trước","Preview source"],displayTimeline:["Timeline","Timeline"],
  displayDiagnostic:["LED Diagnostic","LED Diagnostic"],displayPattern:["Mẫu LED","LED pattern"],
  displayCorners:["Bốn góc","Four corners"],displayRows:["Quét hàng","Scan rows"],displayColumns:["Quét cột","Scan columns"],
  displayRunDiagnostic:["Chạy trên LED","Run on LED"],displayStopDiagnostic:["Dừng","Stop"],
  displayRotation:["Xoay từng module","Per-module rotation"],displayMirror:["Lật ngang","Mirror horizontally"],
  displayOrder:["Thứ tự module (trái → phải)","Module order (left → right)"],
  displayDinNote:["Module 0 nhận DIN trực tiếp. Mẫu kiểm tra chạy trong 45 giây.","DIN feeds module 0. Test patterns run for 45 seconds."],
  displayFont:["Font editor 3×5","3×5 font editor"],displayGlyph:["Ký tự ASCII","ASCII character"],
  displayResetGlyph:["Khôi phục ký tự mặc định","Restore default glyph"],displayUpdateFrame:["Cập nhật frame đã chọn","Update selected frame"],
  displayCopyFrame:["Sao chép","Duplicate"],displayDeleteFrame:["Xóa","Delete"],
  displaySampleMissing:["Chưa có mẫu từ SLAVE","Waiting for a SLAVE sample"],displayDuration:["Thời lượng (ms)","Duration (ms)"],
  displayStoragePending:["Đang lưu NVS","Saving to NVS"],displayStorageUnavailable:["SLAVE không mở được NVS","SLAVE could not open NVS"],
  peripherals:["Ngoại vi ESP32","ESP32 peripherals"], environmentTitle:["Nhiệt độ và độ ẩm","Temperature and humidity"],
  tempUnit:["Đơn vị nhiệt độ","Temperature unit"], environmentHistory:["Lịch sử nhiệt độ và độ ẩm","Temperature and humidity history"],
  environmentHistoryNote:["Nhiệt độ màu lục, độ ẩm màu lam. Lưu tối đa 120 mẫu trong phiên này.","Green shows temperature, blue shows humidity. This tab holds up to 120 samples."],
  tempHigh:["Nhiệt độ cao (°C)","High temperature (°C)"], humidityLow:["Độ ẩm thấp (%)","Low humidity (%)"], humidityHigh:["Độ ẩm cao (%)","High humidity (%)"],
  iotUnavailable:["Cần firmware V0.4 trên MASTER và SLAVE để đọc ngoại vi SLAVE.","V0.4 firmware on both boards is needed for SLAVE telemetry."],
  iotOffline:["SLAVE mất kết nối UART.","SLAVE is offline on UART."],iotWaiting:["Đang chờ dữ liệu mới.","Waiting for a fresh sample."],iotFresh:["Đã nhận dữ liệu từ SLAVE.","Received telemetry from SLAVE."],
  iot_disabled:["Đã tắt","Disabled"],iot_unverified:["Chưa xác minh","Unverified"],iot_ready:["Đang đo","Measuring"],iot_stale:["Mẫu đã cũ","Stale"],iot_error:["Lỗi đo","Measurement error"],
  iotTemp:["Nhiệt độ","Temperature"],iotHumidity:["Độ ẩm","Humidity"],iotStats:["Thấp / Cao / Trung bình trong phiên","Session low / high / average"],
  iotDirection:["Hướng","Direction"],iotNormalized:["Giá trị hiệu chuẩn","Normalized input"],iotUncalibrated:["Cần hiệu chuẩn trắng và đen","White and black calibration required"],
  iotConfigure:["Cấu hình ngoại vi","Configure peripherals"],iotWiring:["Đã xác minh chân, mức điện áp và pull-up ngoài cho SW","Pins, voltage and the SW external pull-up are verified"],
  iotOn:["Bật","Enable"],iotOff:["Tắt","Disable"],iotAxisConfirm:["Xác nhận hướng joystick","Confirm joystick directions"],iotSensitivity:["Độ nhạy (%)","Sensitivity (%)"],
  iotInvert:["Đảo hướng","Invert"],iotWhite:["Lưu mẫu trắng","Capture white"],iotBlack:["Lưu mẫu đen","Capture black"],iotCycle:["Luân phiên","Cycle"],
  rgbMirror:["Theo màu TCS3200","Mirror TCS3200 color"],
  autoTrigger:["Điều kiện","Trigger"], autoTemp:["Nhiệt độ cao","High temperature"],
  autoHumidity:["Độ ẩm cao","High humidity"], autoRed:["Nhận diện đỏ","Red object"],
  autoNetwork:["MASTER mất Wi-Fi","MASTER Wi-Fi disconnected"], autoThreshold:["Ngưỡng (°C hoặc %)","Threshold (°C or %)"],
  autoDisplay:["Màn hình LED","LED display"], autoKeep:["Giữ màn hình hiện tại","Keep current display"],
  autoTempView:["Nhiệt độ","Temperature"], autoHumidityView:["Độ ẩm","Humidity"],
  autoEnable:["Bật quy tắc","Enable rule"], autoDisable:["Tắt quy tắc","Disable rule"],
  autoFires:["Số lần kích hoạt","Trigger count"], autoQueued:["Đã gửi lệnh","Command queued"],
  iotD0:["Giữa","Center"],iotD1:["Lên","Up"],iotD2:["Phải","Right"],iotD3:["Xuống","Down"],iotD4:["Trái","Left"],
  rgbWired:["Đã kiểm dây và điện trở HW-479","HW-479 wiring and resistors checked"],rgbColor:["Màu","Color"],rgbStatic:["Màu cố định","Static"],
  rgbBlink:["Nhấp nháy","Blink"],rgbBreathe:["Sáng tối dần","Breathing"],rgbRainbow:["Cầu vồng","Rainbow"],
  rgbSeconds:["Tự tắt (giây)","Auto-off (seconds)"],rgbApply:["Bật RGB","Turn RGB on"],rgbOff:["Tắt RGB","Turn RGB off"],
  rgbOperating:["PWM đang chạy. Cần quan sát LED để xác nhận.","PWM active. Observe the LED to verify output."],
  rgbConfirm:["Hãy kiểm dây và điện trở trước khi bật PWM.","Check wiring and resistors before enabling PWM."],
  games:["Game Center","Game Center"],gameKeys:["Giữ A để mở menu trên LED. Dùng 2, 4, 6, 8 để di chuyển, 5 để tạm dừng, 0 để chơi lại và # để thoát.","Hold A for the LED menu. Use 2, 4, 6 and 8 to move, 5 to pause, 0 to restart and # to exit."],
  gameDifficulty:["Độ khó","Difficulty"],gameEasy:["Dễ","Easy"],gameNormal:["Vừa","Normal"],gameHard:["Khó","Hard"],
  gamePause:["Tạm dừng / tiếp tục","Pause / resume"],gameExit:["Thoát game","Exit game"],gameScore:["Điểm","Score"],gameHigh:["Kỷ lục","High score"],
  gameState0:["Đã thoát","Exited"],gameState1:["Menu","Menu"],gameState2:["Đang chơi","Playing"],gameState3:["Tạm dừng","Paused"],
  gameState4:["Kết thúc","Game over"],gameState5:["Đã thắng","Won"],
  displayUnavailable:["Runtime SLAVE dùng firmware trên thiết bị.","Connect to the firmware dashboard for SLAVE runtime."],
  displayOnline:["SLAVE đã kết nối","SLAVE connected"],display_busy_or_offline:["SLAVE đang bận hoặc mất kết nối.","SLAVE is busy or offline."],
  dnsReady: ["Hub đang nhận truy vấn, upstream đã phản hồi và có danh sách chặn. Hãy thử trực tiếp trên từng thiết bị trước khi dùng DNS này.", "The Hub is listening, its upstream answered and rules are loaded. Test from each device before using it as DNS."],
  dnsSetupSim: ["Mô phỏng (Simulation). Mở dashboard trên ESP32 để lấy địa chỉ DNS thật.", "Simulation. Open the ESP32 dashboard for a live DNS address."],
  dnsNotListening: ["Hub chưa sẵn sàng. Cần Wi-Fi STA và DNS listener hoạt động.", "The Hub needs an active STA connection and DNS listener."],
  dnsNoRules: ["Resolver hoạt động nhưng chưa có rule chặn. Xác nhận danh sách chặn trước khi triển khai AdBlock.", "The resolver is up and has no blocking rules. Confirm a blocklist before using AdBlock."],
  dnsFilteringPaused: ["AdBlock đang tắt hoặc tạm dừng.", "AdBlock is off or paused."],
  dnsUpstreamUnverified: ["Upstream chưa được xác minh hoặc đang suy giảm. Chạy kiểm tra trực tiếp trước khi đặt Hub làm DNS chính.", "The upstream is unverified or degraded. Run a direct check before choosing the Hub as primary DNS."],
  dnsHealthUnavailable: ["Chưa đọc được trạng thái hiện tại. Kiểm tra kết nối và thử lại.", "Current status is unavailable. Check the connection and retry."],
  dnsPolicyUnverified: ["Chưa xác minh danh sách chặn hiện tại.", "Current blocking rules could not be verified."],
  dnsRuleCount: ["Rule chặn đã nạp", "Loaded blocking rules"],
  dnsDirect: ["Kiểm tra trực tiếp qua Hub", "Test the Hub directly"],
  dnsDirectSelect: ["Chọn lệnh để sao chép", "Select command to copy"],
  dnsDirectHelp: ["Chạy lệnh trên máy cùng mạng. Sau khi đổi DNS, thử lại không ghi địa chỉ server để kiểm tra đường mặc định.", "Run the command on a device on the same network. After setup, repeat it without a server address to test the default path."],
  dnsRouter: ["Router", "Router"], dnsSecure: ["Secure DNS, IPv6 và DNS dự phòng", "Secure DNS, IPv6 and fallback resolvers"],
  dnsRestore: ["Khôi phục DNS cũ", "Restore previous DNS"],
  dnsStepsWindows: ["Ghi lại DNS hiện tại. Mở Settings → Network & internet → Wi-Fi hoặc Ethernet → thuộc tính kết nối. Tại DNS server assignment, chọn Edit → Manual, bật IPv4 rồi điền IP Hub. Giữ IP assignment theo DHCP. Hub dùng DNS UDP/TCP cổng 53.", "Record the existing DNS settings. Open Settings → Network & internet → Wi-Fi or Ethernet → connection properties. Edit DNS server assignment, select Manual, enable IPv4 and use the Hub IP. Keep IP assignment on DHCP. The Hub uses plain DNS on port 53."],
  dnsStepsAndroid: ["Nếu thiết bị cho đặt DNS riêng của Wi-Fi, dùng IP Hub cho mạng này. Private DNS dạng hostname yêu cầu DNS-over-TLS. Nếu cần giữ DHCP hoặc mục DNS chỉ có trong cấu hình IP tĩnh, dùng DNS cấp qua router dành cho mạng này.", "If your device supports per-network Wi-Fi DNS, use the Hub IP for this network. Private DNS provider hostname requires DNS-over-TLS. To keep DHCP, use a router-advertised resolver if the phone only exposes DNS with static IP settings."],
  dnsStepsIos: ["Vào Settings → Wi-Fi → nút thông tin của mạng → Configure DNS → Manual. Ghi lại các DNS đang có, thêm IP Hub và lưu cho mạng này. Để quay lại DNS cấp qua DHCP, chọn Automatic.", "Open Settings → Wi-Fi → the network’s Info button → Configure DNS → Manual. Record the existing servers, add the Hub IP and save for this network. Choose Automatic to return to DHCP-provided DNS."],
  dnsStepsRouter: ["Sao lưu cấu hình LAN trước. Khi đã thử thành công trên một máy, có thể đặt DHCP DNS IPv4 của LAN thành IP Hub. Giữ IP Hub ổn định bằng DHCP reservation. Xem riêng DNS được phát qua IPv6 và giữ trang quản trị router để hoàn nguyên.", "Save the LAN settings first. After testing one device, you can advertise the Hub as the IPv4 LAN DNS server through DHCP. Use a DHCP reservation for a stable Hub address. Review IPv6 DNS advertisements separately and keep router access available for rollback."],
  dnsStepsSecure: ["Secure DNS/DoH của trình duyệt, Private DNS của hệ điều hành hoặc VPN có thể chọn resolver riêng. DNS IPv6 hoặc DNS dự phòng cũng có thể đi vòng qua Hub. Bản ghi AAAA vẫn truy vấn được qua IPv4. Kiểm tra đường mặc định trước khi quyết định giữ hay thay từng thiết lập trên mạng tin cậy.", "Browser Secure DNS/DoH, OS Private DNS or a VPN can pick its own resolver. IPv6 DNS and alternate resolvers may also bypass the Hub. AAAA records still work through an IPv4 resolver. Check the default path before changing settings on a trusted network."],
  dnsStepsRestore: ["Trả DNS của thiết bị về Automatic/DHCP hoặc nhập lại danh sách đã ghi. Nếu đổi DHCP DNS trên router, khôi phục giá trị cũ rồi kết nối lại Wi-Fi để nhận lease. Khôi phục Secure DNS/Private DNS nếu đã đổi và thử lại truy vấn mặc định.", "Restore Automatic/DHCP DNS or re-enter the recorded servers. If router DHCP DNS was changed, restore it and reconnect Wi-Fi to renew the lease. Restore any Secure DNS or Private DNS settings you changed and retest the default path."],
  invalid_input: ["Dữ liệu nhập không hợp lệ.", "Invalid input."], invalid_password: ["Sai mật khẩu.", "Incorrect password."],
  rate_limited: ["Quá nhiều lần thử. Hãy đợi một phút.", "Too many attempts. Wait one minute."],
  request_failed: ["Thao tác thất bại. Hãy thử lại.", "The request failed. Try again."],
  scanning: ["Đang quét…", "Scanning…"], loading: ["Đang tải…", "Loading…"],
  simulation_started: ["Khởi tạo mô phỏng", "Simulation initialized"], admin_configured: ["Đã thiết lập quản trị", "Administrator configured"],
  configuration_saved: ["Đã lưu cấu hình", "Configuration saved"], dns_cache_cleared: ["Đã xóa cache DNS", "DNS cache cleared"],
};
const glyphs = {
  hub: "M12 3v4m0 10v4M4.2 7.5l3.5 2m8.6 5 3.5 2m0-9-3.5 2m-8.6 5-3.5 2M12 7l4.3 2.5v5L12 17l-4.3-2.5v-5L12 7Z",
  grid: "M3 3h7v7H3zM14 3h7v7h-7zM3 14h7v7H3zM14 14h7v7h-7z",
  shield: "M12 22s8-4 8-12V5l-8-3-8 3v5c0 8 8 12 8 12Zm-3-10 2 2 4-4",
  list: "M8 6h13M8 12h13M8 18h13M3 6h1m-1 6h1m-1 6h1",
  layers: "m12 3 9 5-9 5-9-5 9-5Zm-9 9 9 5 9-5m-18 4 9 5 9-5",
  device: "M3 4h18v13H3zM8 21h8m-4-4v4", wifi: "M3 9a15 15 0 0 1 18 0M6 13a10 10 0 0 1 12 0m-9 4a5 5 0 0 1 6 0m-3 4h.01",
  bolt: "M13 2 4 14h7l-1 8 10-12h-7l1-8Z", pulse: "M2 12h5l3-7 4 14 3-7h5",
  chip: "M6 6h12v12H6zM9 9h6v6H9zM9 2v4m6-4v4M9 18v4m6-4v4M2 9h4m-4 6h4m12-6h4m-4 6h4",
  robot: "M4 8h16v12H4zM12 8V4m-2 0h4M8 13h.01M16 13h.01M8 17h8M1 12v4m22-4v4",
  disk: "M4 4h16v16H4zM4 15h16m-12 2h1m3 0h1", lock: "M5 10h14v11H5zM8 10V7a4 4 0 0 1 8 0v3m-4 5v2",
  settings: "M12 2v4m0 12v4M2 12h4m12 0h4M5 5l3 3m8 8 3 3m0-14-3 3m-8 8-3 3M16 12a4 4 0 1 1-8 0 4 4 0 0 1 8 0Z",
  upload: "M12 16V3m-5 5 5-5 5 5M4 16v5h16v-5", info: "M12 8h.01M12 11v6m9-5a9 9 0 1 1-18 0 9 9 0 0 1 18 0Z",
  sun: "M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19m0-14-1.5 1.5m-11 11L5 19m11-7a4 4 0 1 1-8 0 4 4 0 0 1 8 0Z",
  moon: "M21 13A9 9 0 0 1 11 3a9 9 0 1 0 10 10Z", rotate: "M20 8a8 8 0 1 0 0 8m0-13v5h-5",
  arrow: "M5 12h14m-6-6 6 6-6 6", menu: "M3 6h18M3 12h18M3 18h18",
  gauge: "M4 19a9 9 0 1 1 16 0H4Zm8-4 4-4", flask: "M9 3h6m-5 0v7L4 20h16l-6-10V3m-7 12h10",
};
const groups = [
  ["operations", [["overview", "grid"], ["dns", "shield"], ["dns-setup", "settings"], ["queries", "list"], ["blocks", "layers"]]],
  ["network", [["devices", "device"], ["wifi", "wifi"], ["wol", "bolt"], ["monitor", "pulse"], ["iot", "chip"], ["robot", "robot"], ["display", "grid"], ["peripherals", "chip"], ["games", "grid"]]],
  ["edge", [["camera","device"],["vision","grid"],["models","layers"],["bench","gauge"],["dataset","disk"]]],
  ["system", [["logs", "list"], ["storage", "disk"], ["security", "lock"], ["settings", "settings"], ["ota", "upload"], ["about", "info"], ["sim", "flask"]]],
];
const moduleFor = {dns:"dns", queries:"dns", blocks:"dns", devices:"network_devices",
  wifi:"wifi_analyzer", wol:"wol", monitor:"monitor", iot:"iot", robot:"robot", ota:"ota"};
const routes = new Set(groups.flatMap(([, items]) => items.map(([page]) => page)));
let lang = localStorage.getItem("totet-lang") === "en" ? "en" : "vi";
let theme = localStorage.getItem("totet-theme") === "light" ? "light" : "dark";
let session = null;
let snapshot = null;
let rules = null;
let dnsSetupPolicy = null;
let dnsClientEvidence = null;
let lastDnsIpChange = "";
let displayState = null;
let peripheralState = null;
let peripheralRequest = null;
let iotCommandPending = false;
let gameRequest = null;
let gameCommandPending = false;
const environmentHistory = [];
let displayEditorRevision = null;
let displayEditorDirty = false;
const displayFrames = [];
let displayFrameSelected = -1;
let displayPreviewStart = 0;
let displayOrientationDirty = false;
let displayOrientationPending = false;
const displayGlyphDrafts = new Map();
const displayFont = [
  [31,17,31],[2,31,16],[29,21,23],[21,21,31],[7,4,31],[23,21,29],[31,21,29],[1,1,31],[31,21,31],[23,21,31],
  [30,5,30],[31,21,10],[14,17,17],[31,17,14],[31,21,17],[31,5,1],[14,17,29],[31,4,31],[17,31,17],
  [8,16,15],[31,4,27],[31,16,16],[31,2,31],[31,14,31],[14,17,14],[31,5,2],[14,25,30],[31,13,22],
  [18,21,9],[1,31,1],[15,16,15],[7,24,7],[31,8,31],[27,4,27],[3,28,3],[25,21,19],
];
const displayModes = ["Clock","Date","Text","Sine","Rain","Equalizer (simulation)","Snake","Starfield","Heartbeat",
  "Auto","IP / DNS","Stopwatch","Fire","Ping-pong","Loading","Pixel art","Countdown","Playlist"];
let page = "overview";
let range = 24;
let queryItems = [];
let selectedSsid = null;
let refreshRequest = null;

function l(key) { return labels[key]?.[lang === "en" ? 1 : 0] ?? key; }
function node(tag, text, className) {
  const element = document.createElement(tag);
  if (text !== undefined) element.textContent = text;
  if (className) element.className = className;
  return element;
}
function shape(tag, attributes) {
  const element = document.createElementNS(svgns, tag);
  Object.entries(attributes).forEach(([key, value]) => element.setAttribute(key, value));
  return element;
}
function icon(name) {
  const svg = shape("svg", {class:"icon", viewBox:"0 0 24 24", fill:"none", stroke:"currentColor",
    "stroke-width":1.65, "stroke-linecap":"round", "stroke-linejoin":"round", "aria-hidden":"true"});
  svg.append(shape("path", {d:glyphs[name]}));
  return svg;
}
function localize() {
  document.documentElement.lang = lang;
  document.documentElement.dataset.theme = theme;
  document.querySelectorAll("[data-l]").forEach((element) => { element.textContent = l(element.dataset.l); });
  $("language").textContent = lang === "vi" ? "EN" : "VI";
  $("language").setAttribute("aria-label", lang === "vi" ? "Switch to English" : "Chuyển sang tiếng Việt");
  $("theme").setAttribute("aria-label", lang === "vi" ? "Đổi giao diện" : "Toggle theme");
  $("theme").replaceChildren(icon(theme === "dark" ? "sun" : "moon"));
}
async function api(path, payload, contentType = "application/json") {
  const opts = {cache:"no-store"};
  if (payload !== undefined) {
    opts.method = "POST";
    opts.headers = {"Content-Type":contentType, "X-CSRF-Token":session?.csrf ?? ""};
    opts.body = contentType === "application/json" ? JSON.stringify(payload) : payload;
  }
  const response = await fetch("/api/v1/" + path, opts);
  const data = await response.json();
  if (!response.ok) {
    if (response.status === 401 && path !== "auth/login") {
      session = null;
      snapshot = null;
      void bootstrap();
    }
    throw new Error(data.error ?? "request_failed");
  }
  return data;
}
function showAuth() {
  endVision();
  $("console").hidden = true;
  $("auth").hidden = false;
  $("nav").replaceChildren();
  const setup = session?.setup_required;
  $("auth-title").textContent = l(setup ? "titleSetup" : "titleLogin");
  $("auth-help").textContent = l(setup ? "setupHelp" : "loginHelp");
  $("auth-submit").textContent = l(setup ? "setup" : "login");
  $("auth-form").elements.password.autocomplete = setup ? "new-password" : "current-password";
}
async function bootstrap() {
  if (!session) $("initial-loading").hidden = false;
  try {
    session = await api("auth/session");
    snapshot = null;
    const simulated = session.mode === "simulation";
    $("mode").hidden = false;
    $("mode").classList.toggle("live", !simulated);
    $("mode-label").textContent = simulated ? "SIMULATION MODE" : "LIVE MODE";
    $("query-form").hidden = $("sim-dns-note").hidden = !simulated;
    $("connection-error").hidden = true;
    if (!session.authenticated) { showAuth(); return; }
    $("auth").hidden = true;
    $("console").hidden = false;
    await refresh();
    await navigate();
  } catch {
    $("connection-error").hidden = false;
  } finally {
    $("initial-loading").hidden = true;
  }
}
function fmt(value) { return value == null ? "N/A" : new Intl.NumberFormat(lang).format(value); }
function dur(seconds) {
  if (seconds == null) return "N/A";
  return [Math.floor(seconds / 3600), Math.floor(seconds / 60) % 60, seconds % 60]
    .map((part) => String(part).padStart(2, "0")).join(":");
}
function size(bytes) {
  if (bytes == null) return "N/A";
  return bytes >= 1048576 ? (bytes / 1048576).toFixed(2) + " MiB" : Math.round(bytes / 1024) + " KiB";
}
function statusMark(status) {
  const tone = {active:"good", online:"good", offline:"bad", loop:"bad", degraded:"simulated", simulated:"simulated", ap:"simulated"}[status] ?? "neutral";
  const badge = node("span", undefined, "badge " + tone);
  badge.append(node("i", undefined, "dot"), document.createTextNode(l(status ?? "unknown")));
  return badge;
}
function detail(id, values) {
  $(id).replaceChildren(...values.map(([name, value]) => {
    const row = node("div");
    row.append(node("dt", l(name)), node("dd", value ?? "N/A"));
    return row;
  }));
}
function empty(container, key = "empty") { container.replaceChildren(node("p", l(key), "empty")); }
function chart(dns) {
  const target = $("traffic-chart");
  if (!dns?.history?.length) { empty(target); return; }
  const series = [
    {values: dns.history_allowed.slice(-range), code: "allowed"},
    {values: dns.history_blocked.slice(-range), code: "deny"},
  ];
  const width = Math.max(240, Math.round(target.getBoundingClientRect().width));
  const right = width - 14;
  const plot = right - 39;
  const svg = shape("svg", {viewBox:"0 0 " + width + " 180", role:"img", "aria-label":l("traffic"),
    preserveAspectRatio:"none"});
  const def = shape("defs", {});
  const gradient = shape("linearGradient", {id:"chart-fill", x2:"0", y2:"1"});
  gradient.append(shape("stop", {"stop-color":"var(--cyan)", "stop-opacity":".28"}),
    shape("stop", {offset:"1", "stop-color":"var(--cyan)", "stop-opacity":".01"}));
  def.append(gradient);
  svg.append(def);
  const max = Math.max(20, Math.ceil(Math.max(...series.flatMap(({values}) => values)) / 20) * 20);
  for (let index = 0; index <= 4; index += 1) {
    const y = 151 - 137 * index / 4;
    svg.append(shape("line", {x1:39, x2:right, y1:y, y2:y, class:"gridline"}));
    const tick = shape("text", {x:3, y:y+4, class:"axis"});
    tick.textContent = max * index / 4;
    svg.append(tick);
  }
  for (let index = 0; index <= 4; index += 1) {
    const tick = shape("text", {x:39 + index * plot / 4, y:173,
      "text-anchor":index === 4 ? "end" : index === 0 ? "start" : "middle", class:"axis"});
    tick.textContent = index === 4 ? "0h" : "−" + (range - index * range / 4) + "h";
    svg.append(tick);
  }
  for (const {values, code} of series) {
    const coords = values.map((value, index) =>
      [39 + plot * index / Math.max(1, values.length - 1), 151 - 137 * value / max]);
    const trace = coords.map(([x,y], index) => (index ? "L" : "M") + x.toFixed(1) + " " + y.toFixed(1)).join(" ");
    if (code === "allowed") svg.append(shape("path", {d:trace + " L" + right + " 151 H39 Z", class:"under"}));
    svg.append(shape("path", {d:trace, class:"trace " + code}));
    coords.forEach(([x,y], index) => {
      const point = shape("circle", {cx:x, cy:y, r:8, fill:"transparent"});
      const title = shape("title", {});
      title.textContent = l(code) + " · " + fmt(values[index]);
      point.append(title);
      svg.append(point);
    });
  }
  target.replaceChildren(svg);
}
function table(id, columns, rows) {
  const target = $(id);
  if (!rows?.length) { empty(target); return; }
  const wrapper = node("div", undefined, "table-wrap");
  const grid = node("table");
  const head = grid.createTHead().insertRow();
  columns.forEach((key) => {
    const label = node("th", l(key));
    label.scope = "col";
    head.append(label);
  });
  const body = grid.createTBody();
  rows.forEach((row) => {
    const tr = body.insertRow();
    row.forEach((value) => {
      const cell = tr.insertCell();
      if (value instanceof HTMLElement) cell.append(value);
      else cell.textContent = value ?? "N/A";
    });
  });
  wrapper.append(grid);
  target.replaceChildren(wrapper);
}
function renderNavigation() {
  $("nav").replaceChildren();
  for (const [group, items] of groups) {
    $("nav").append(node("p", l(group), "nav-group"));
    for (const [route, glyph] of items) {
      if (route === "sim" && session.mode !== "simulation") continue;
      const link = node("a", undefined, "nav-link");
      link.href = "#" + route;
      if (route === page) link.setAttribute("aria-current", "page");
      link.append(icon(glyph), node("span", l(route)));
      $("nav").append(link);
    }
  }
}
function renderStatus() {
  if (!snapshot) return;
  const {status, dns, devices} = snapshot;
  $("side-version").textContent = "v" + status.version;
  $("foot-label").textContent = status.hostname + " · v" + status.version;
  function signal(title, glyph, value) {
    const row = node("div", undefined, "signal");
    row.append(icon(glyph), node("span", title));
    row.append(value instanceof HTMLElement ? value : node("strong", value));
    return row;
  }
  $("signals").replaceChildren(
    signal("Wi-Fi", "wifi", statusMark(status.wifi.state)), signal("IP", "hub", status.wifi.ip ?? "N/A"),
    signal(l("upstream"), "pulse", statusMark(dns?.upstream==="unknown" && dns?.listening ? "awaiting_upstream" : dns?.upstream)), signal(l("latency"), "gauge", dns?.latency_ms == null ? "N/A" : fmt(dns.latency_ms) + " ms"),
    signal(l("uptime"), "bolt", dur(status.uptime_s)));
  $("wifi-error").hidden = status.wifi.state !== "offline";
  const wifi = status.wifi;
  const feedback = $("wifi-recovery");
  const phase = {recovery: "wifiRecovery", retry: "wifiRetry", association_auth: "wifiAssociation",
    dhcp: "wifiLease", handoff: "wifiHandoff"}[wifi.phase];
  feedback.hidden = !phase && !wifi.rolled_back;
  feedback.replaceChildren();
  if (wifi.rolled_back) feedback.append(l("wifiRollback") + " ");
  if (phase) feedback.append(l(phase));
  if (wifi.state !== "online" && Number.isInteger(wifi.disconnect_reason)) {
    const reason = wifi.disconnect_reason;
    const diagnosis = [2, 15, 202, 204].includes(reason) ? "wifiAuthentication" :
      [201, 210, 211, 212].includes(reason) ? "wifiNotFound" : null;
    feedback.append(` ${l("wifiReason")} ${reason}.`, diagnosis ? ` ${l(diagnosis)}` : "");
  }
  if (wifi.phase === "handoff" && /^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$/.test(wifi.ip ?? "")) {
    const link = node("a", wifi.ip);
    link.href = `http://${wifi.ip}/`;
    feedback.append(" ", link);
  }
  $("quick-dns").hidden = !dns || page !== "overview";
  if (dns) {
    const button = $("quick-dns");
    button.textContent = l(dns.enabled ? "dnsOn" : "dnsOff");
    button.setAttribute("aria-pressed", String(dns.enabled));
    button.setAttribute("aria-label", l(dns.enabled ? "disableDNS" : "enableDNS"));
  }
  if (page === "dns") renderDnsStats(dns);
  if (page !== "overview") return;
  const ratio = dns ? ((dns.total ? dns.blocked / dns.total : 0) * 100).toFixed(1) + "%" : "N/A";
  const metrics = [["total", fmt(dns?.total), "totalNote", "pulse"], ["blocked", fmt(dns?.blocked), "blockedNote", "shield"],
    ["blockRate", ratio, "rateNote", "gauge"], ["deviceCount", fmt(devices?.items.length), "detected", "device"]];
  $("metrics").replaceChildren(...metrics.map(([title, value, note, glyph]) => {
    const box = node("article", undefined, "panel metric");
    const head = node("div", l(title), "metric-head");
    const mark = node("span", undefined, "metric-icon");
    mark.append(icon(glyph));
    head.append(mark);
    box.append(head, node("div", value, "metric-value"), node("p", l(note), "metric-note"));
    return box;
  }));
  chart(dns);
  const top = dns?.top_blocked || [];
  if (!top.length) empty($("top-domains"));
  else $("top-domains").replaceChildren(...top.map(({domain, count}) => {
    const row = node("div", undefined, "top-row");
    const heading = node("div", undefined, "top-text");
    const progress = node("progress");
    progress.max = top[0].count;
    progress.value = count;
    progress.setAttribute("aria-label", domain);
    heading.append(node("span", domain), node("strong", fmt(count)));
    row.append(heading, progress);
    return row;
  }));
  detail("resources", [["heap", size(status.heap_free_bytes)], ["heapMin", size(status.heap_min_bytes)],
    ["psram", size(status.psram_free_bytes) + " / " + size(status.psram_total_bytes)],
    ["flash", size(status.flash_app_bytes) + " / " + size(status.flash_total_bytes)],
    ["rssi", status.wifi.rssi_dbm == null ? "N/A" : status.wifi.rssi_dbm + " dBm"], ["version", "v" + status.version]]);
  const modules = [["system","system"], ["dns","dns"], ["devices","network_devices"], ["security","security"]];
  const expanded = $("modules").querySelector("details")?.open ?? false;
  $("modules").replaceChildren(...modules.map(([name, key]) => {
    const item = node("div", undefined, "module-item");
    item.append(node("span", l(name)), statusMark(status.modules[key]));
    return item;
  }));
  const other = Object.entries(status.modules).filter(([key]) => !modules.some(([, listed]) => listed === key));
  const details = node("details", undefined, "module-extra");
  details.open = expanded;
  details.append(node("summary", l("modules")));
  other.forEach(([key, value]) => {
    const pageKey = Object.keys(moduleFor).find((name) => moduleFor[name] === key);
    const item = node("div", undefined, "module-item");
    item.append(node("span", l(pageKey ?? key)), statusMark(value));
    details.append(item);
  });
  $("modules").append(details);
}
async function refresh() {
  if (!session?.authenticated) return;
  if (refreshRequest) return refreshRequest;
  refreshRequest = (async () => {
    $("refresh").disabled = true;
    try {
      const status = await api("system/status");
      const [dns, devices, policy] = await Promise.all([
        status.modules.dns === "not_implemented" ? null : api("dns/stats"),
        status.modules.network_devices === "not_implemented" ? null : api("network/devices"),
        page === "dns-setup" && status.mode === "firmware" && status.modules.dns !== "not_implemented" ?
          api("dns/blocklist").catch(() => null) : null,
      ]);
      snapshot = {status, dns, devices};
      if (page === "dns-setup") dnsSetupPolicy = policy;
      renderStatus();
      if (page === "queries") await refreshQueries();
      if (page === "display") await refreshDisplay();
      if (page === "peripherals") await refreshPeripherals();
      $("connection-error").hidden = true;
    } catch {
      if (session?.authenticated) $("connection-error").hidden = false;
    } finally {
      if (page === "dns-setup") renderDnsSetup();
      $("refresh").disabled = false;
    }
  })();
  try { await refreshRequest; } finally { refreshRequest = null; }
}

function renderDnsSetup() {
  const {status, dns} = snapshot ?? {};
  const simulation = session?.mode === "simulation";
  const fresh = status?.mode === "firmware" && $("connection-error").hidden;
  const ip = fresh && status.wifi.state === "online" && /^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$/.test(status.wifi.ip ?? "") ? status.wifi.ip : null;
  const count = dnsSetupPolicy ? dnsSetupPolicy.imported_count + dnsSetupPolicy.deny.length : null;
  const state = simulation ? "dnsSetupSim" : !fresh ? "dnsHealthUnavailable" : !ip || !dns?.listening ? "dnsNotListening" :
    dns.upstream !== "online" || dns.cache_only ? "dnsUpstreamUnverified" : !dns.enabled || dns.paused_s ? "dnsFilteringPaused" :
    count === null ? "dnsPolicyUnverified" : count === 0 ? "dnsNoRules" : "dnsReady";
  $("dns-setup-health").textContent = l(state);
  detail("dns-setup-detail", [["dnsAddress", ip ?? "—"], ["dnsRuleCount", !fresh || count === null ? "—" : fmt(count)]]);
  $("dns-direct-command").value = ip ? `Resolve-DnsName example.com -Server ${ip} -Type A -DnsOnly` : "";
  $("dns-direct-select").disabled = !ip;
  $("dns-client-evidence").disabled = !ip;
  if (ip) {
    const key = `totet-last-dns-ip:${status.hostname}`;
    const previous = localStorage.getItem(key);
    if (previous && previous !== ip) lastDnsIpChange = `${l("dnsIpChanged")} (${previous} → ${ip})`;
    localStorage.setItem(key,ip);
  }
  $("dns-ip-change").textContent = ip ? lastDnsIpChange : "";
  const evidence = dnsClientEvidence;
  const age = evidence ? Date.now() - Date.parse(evidence.capturedAt) : NaN;
  const client = !evidence ? l("dnsClientUnknown") : evidence.hub !== ip || !Number.isFinite(age) || age < -60000 || age > 86400000 ?
    l("dnsClientStale") : evidence.defaultResolver ?
    `${l(evidence.defaultResolver === ip ? "dnsClientHere" : "dnsClientAway")} (${evidence.defaultResolver})` : l("dnsClientUnknown");
  $("dns-client-status").textContent = ip ? client : "";
}

function refreshDisplayEditor(state) {
  const pixels = $("display-pixels");
  if (!pixels.children.length) {
    for (let y=0;y<8;y++) for (let x=0;x<32;x++) {
      const button = node("button");
      button.type = "button";
      button.setAttribute("aria-label", `${x+1}, ${y+1}`);
      button.addEventListener("click", () => {
        displayEditorDirty = true;
        button.setAttribute("aria-pressed",String(button.getAttribute("aria-pressed") !== "true"));
      });
      pixels.append(button);
    }
    const keys = "123A456B789C*0#D";
    for (let i=0;i<keys.length;i++) {
      const select = node("select");
      select.append(new Option("V1",255),...displayModes.map((mode,index) => new Option(mode,index)));
      select.addEventListener("change", () => { displayEditorDirty = true; });
      const label = node("label",`${i+1} · ${keys[i]}`);
      label.append(select);
      $("display-mapping").append(label);
    }
  }
  if (displayEditorDirty || displayEditorRevision === state.revision) return;
  displayEditorRevision = state.revision;
  [...pixels.children].forEach((button,i) => button.setAttribute("aria-pressed",String(!!(state.pixels[i%32] & (1<<(i>>5))))));
  $("display-mapping").querySelectorAll("select").forEach((item,i) => { item.value = state.mapping[i]; });
}

function displayGlyph(character) {
  const key = character.toUpperCase();
  const index = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ".indexOf(key);
  const marks = {"/": [24,4,3], "-": [4,4,4], ":": [0,10,0], ".": [0,16,0]};
  return displayGlyphDrafts.get(key) ?? (index >= 0 && key ? displayFont[index] : marks[key]) ?? [0,0,0];
}

function drawDisplayText(frame, text, start, glyphFor = displayGlyph) {
  Array.from(text).forEach((character,i) => glyphFor(character).forEach((bits,x) => {
    const column = start + i*4 + x;
    if (column >= 0 && column < 32) frame[column] = bits << 1;
  }));
}

function drawDisplayCanvas(id, frame) {
  const canvas = $(id);
  const ctx = canvas.getContext("2d");
  ctx.fillStyle = "#101714";
  ctx.fillRect(0,0,320,80);
  for (let x=0; x<32; ++x) for (let y=0; y<8; ++y) {
    ctx.fillStyle = (frame?.[x] & (1 << y)) ? "#29dda6" : "#26332e";
    ctx.fillRect(x*10+1,y*10+1,8,8);
  }
}

function readDisplayOrientation() {
  const order = $("display-order").value;
  const fps = Number($("display-fps").value);
  if (!validDisplayOrder(order) || !Number.isInteger(fps) || fps<10 || fps>60) return null;
  return [Number($("display-rotation").value), Number($("display-mirror").checked), ...Array.from(order,Number), fps];
}

function validDisplayOrder(order) { return /^[0-3]{4}$/.test(order) && new Set(order).size === 4; }

function previewDisplayOrientation(frame, orientation) {
  if (!orientation) return frame;
  const [rotation,mirror,...order] = orientation;
  const result = new Uint8Array(32);
  for (let x=0; x<32; ++x) for (let y=0; y<8; ++y) {
    if (!(frame[x] & (1 << y))) continue;
    let col = mirror ? 7-x%8 : x%8, row = y;
    for (let turn=0; turn<rotation; ++turn) [col,row] = [7-row,col];
    result[(3-order[Math.floor(x/8)])*8+col] |= 1 << row;
  }
  return result;
}

function previewDiagnostic(frame, pattern, elapsed) {
  const tick = Math.floor(elapsed/200);
  const defaults = character => displayFont["0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ".indexOf(character)];
  switch (pattern) {
    case 1: {
      const corner = Math.floor(elapsed/500)%4;
      frame[corner%2 ? 31 : 0] = corner<2 ? 1 : 128;
      break;
    }
    case 2: frame.fill(1 << (tick%8)); break;
    case 3: frame[tick%32] = 255; break;
    case 4:
      for (let i=0; i<4; ++i) drawDisplayText(frame,String(i+1),i*8+2,defaults);
      break;
    case 5: drawDisplayText(frame,"ABCD",8,defaults); break;
    case 6: drawDisplayText(frame,"TOTET",6,defaults); break;
  }
}

function startDisplayPreview() {
  window.setInterval(() => {
    if (document.hidden || $("display-preview").closest("section").hidden) return;
    const elapsed = Math.max(0,performance.now()-displayPreviewStart);
    let frame = new Uint8Array(32);
    switch ($("display-preview-source").value) {
      case "frames": {
        const total = displayFrames.reduce((sum,entry) => sum+entry.duration_ms,0);
        let offset = total ? elapsed%total : 0;
        for (const entry of displayFrames) {
          if (offset < entry.duration_ms) { frame=entry.columns; break; }
          offset-=entry.duration_ms;
        }
        break;
      }
      case "diagnostic": previewDiagnostic(frame,Number($("display-pattern").value),elapsed); break;
      default: {
        const message = displayState?.online ? $("display-text").value : "TOTET";
        const speed = Number($("display-speed").value);
        drawDisplayText(frame,message,32-Math.floor(elapsed*(2+2*speed)/1000)%(32+4*message.length));
      }
    }
    drawDisplayCanvas("display-preview",previewDisplayOrientation(frame,readDisplayOrientation()));
  }, 33);
}

function updateDisplayRendering(state) {
  const render = state?.render;
  const supported = !!(state?.online && (state.capabilities & 0x20) && render);
  for (const button of document.querySelectorAll("[data-studio-live]")) button.disabled = !supported || !!state.pending;
  drawDisplayCanvas("display-confirmed",render?.power && render.columns);
  const local = render?.utc_epoch ? new Intl.DateTimeFormat("vi-VN",{
    timeZone:"Asia/Ho_Chi_Minh",dateStyle:"short",timeStyle:"medium",hour12:false,
  }).format(render.utc_epoch*1000) : "";
  const storage = render?.storage === "pending" ? l("displayStoragePending") : render?.storage === "unavailable" ? l("displayStorageUnavailable") : "";
  $("display-render-meta").textContent = render ? [local && `${local} UTC+7`,`${render.sample_age_ms} ms`,storage].filter(Boolean).join(" · ") : l("displaySampleMissing");
  if (displayOrientationPending && state?.online && !state.pending) {
    if (state.result === "applied") displayOrientationDirty = false;
    displayOrientationPending = false;
  }
  if (!render || displayOrientationDirty) return;
  const [rotation,mirror,a,b,c,d,fps] = render.orientation;
  $("display-rotation").value = rotation;
  $("display-mirror").checked = !!mirror;
  $("display-order").value = [a,b,c,d].join("");
  $("display-fps").value = fps;
}

async function refreshDisplay() {
  const enabled = snapshot?.status.mode === "firmware" && snapshot.status.modules.display === "active";
  displayState = enabled ? await api("display/status").catch(() => null) : null;
  const state = displayState;
  updateDisplayRendering(state);
  $("display-controls").disabled = !state?.online || !!state.pending;
  if (!state?.online) {
    $("display-health").textContent = l(enabled?"displayOffline":"displayUnavailable");
    displayEditorRevision = null;
    return;
  }
  const key = state.last_key ? ` · S${state.last_key}${state.long_press ? " (long)" : ""}` : "";
  const dns = snapshot.dns;
  const count = dns ? ` · DNS ${fmt(dns.total)} / ${l("blocked")} ${fmt(dns.blocked)} · ${dns.upstream}` : "";
  $("display-health").textContent = `${l("displayOnline")} · ${state.result} · ${state.time_source}${key}${count}`;
  for (const input of document.querySelectorAll("[data-display]")) {
    if (document.activeElement === input) continue;
    if (input.type === "checkbox") input.checked = state[input.dataset.display];
    else input.value = state[input.dataset.display];
  }
  if (document.activeElement !== $("display-text")) $("display-text").value = state.text;
  refreshDisplayEditor(state);
}

function showPeripherals(data) {
  const available = data?.supported;
  $("peripheral-status").textContent = l(!data ? "iotUnavailable" : !data.online ? "iotOffline" :
    !available ? "iotUnavailable" : !data.fresh ? "iotWaiting" : "iotFresh");
  const stateRow = item => [l("status"), item ? l("iot_"+item.state)+(item.error ? ` (${item.error})` : "") : "—"];
  const env = data?.environment;
  const fahrenheit = $("env-unit").value === "f";
  const temp = c => (fahrenheit ? c*1.8+32 : c).toFixed(1)+ (fahrenheit ? " °F" : " °C");
  const tempRows = [stateRow(env)];
  const alarm = $("env-alert");
  alarm.hidden = true;
  if (Number.isFinite(env?.temperature_c)) {
    const id = env.sample_id_ms;
    const prev = environmentHistory.at(-1);
    if (prev && id < prev.id) environmentHistory.length=0;
    if (prev?.id !== id) {
      environmentHistory.push({id,c:env.temperature_c,h:env.humidity_pct});
      if (environmentHistory.length > 120) environmentHistory.shift();
    }
    const stats = environmentHistory.map(entry => entry.c);
    const avg = stats.reduce((sum,value) => sum+value,0)/stats.length;
    tempRows.push([l("iotTemp"),temp(env.temperature_c)],[l("iotHumidity"),env.humidity_pct.toFixed(1)+"%"],
      [l("iotStats"),[Math.min(...stats),Math.max(...stats),avg].map(temp).join(" / ")]);
    const thresholds = [["env-high",env.temperature_c,"tempHigh",true],["env-low-h",env.humidity_pct,"humidityLow",false],
      ["env-high-h",env.humidity_pct,"humidityHigh",true]];
    const alerts = thresholds.filter(([id,value,,upper]) => $(id).value && $(id).checkValidity() &&
      (upper ? value > Number($(id).value) : value < Number($(id).value))).map(([, ,label]) => l(label));
    alarm.hidden = !alerts.length;
    alarm.textContent = alerts.join(" · ");
  }
  detail("environment-values",tempRows);
  const chart = $("env-history").getContext("2d");
  chart.clearRect(0,0,320,96);
  for (const [key,color,range] of [["c","#25ae83",60],["h","#589edf",100]]) {
    chart.beginPath(); chart.strokeStyle=color; chart.lineWidth=2;
    environmentHistory.forEach((entry,i) => chart.lineTo(i*318/Math.max(1,environmentHistory.length-1)+1,
      94-92*Math.min(1,Math.max(0,entry[key]/range))));
    chart.stroke();
  }
  const joy = data?.joystick;
  const joyRows = [stateRow(joy)];
  if (Number.isFinite(joy?.raw_x)) joyRows.push(["ADC X / Y",`${joy.raw_x} / ${joy.raw_y}`],
    [l("iotNormalized"),`${joy.x} / ${joy.y}`],[l("iotDirection"),l("iotD"+joy.direction)]);
  detail("joystick-values",joyRows);
  const pad = $("joystick-pad");
  pad.style.setProperty("--joy-x",`${(joy?.x ?? 0)*.045}px`);
  pad.style.setProperty("--joy-y",`${(joy?.y ?? 0)*.045}px`);
  const col = data?.color;
  const colRows = [stateRow(col)];
  if (Number.isFinite(col?.clear_hz)) for (const name of ["red","green","blue","clear"]) {
    colRows.push([name.toUpperCase(),fmt(col[name+"_hz"])+" Hz"]);
  }
  const swatch = $("iot-color-swatch");
  swatch.hidden = !col?.calibrated;
  if (col?.calibrated) {
    const hex = "#"+[col.r,col.g,col.b].map(v => v.toString(16).padStart(2,"0")).join("").toUpperCase();
    swatch.style.backgroundColor = hex;
    colRows.push(["HEX",hex]);
    if (col.name) colRows.push([l("rgbColor"),col.name]);
  } else if (Number.isFinite(col?.clear_hz)) colRows.push(["RGB",l("iotUncalibrated")]);
  detail("iot-color-values",colRows);
}

async function refreshPeripherals() {
  if (peripheralRequest) return peripheralRequest;
  const live = snapshot?.status.mode === "firmware";
  peripheralRequest = (async () => {
    const [data,rgb,automation] = live ? await Promise.all([api("iot/peripherals").catch(() => null),
      api("iot/rgb").catch(() => null), api("iot/automation").catch(() => null)]) : [null,null,null];
    if (page !== "peripherals") return;
    peripheralState=data;
    showPeripherals(data);
    $("iot-config-controls").disabled=!data?.control || iotCommandPending;
    $("rgb-controls").disabled=!rgb?.available;
    $("rgb-status").textContent=l(!rgb?.available ? "not_implemented" : rgb.fault ? "iot_error" :
      rgb.active ? "rgbOperating" : "iot_disabled");
    $("automation-controls").disabled=!automation?.available;
    $("automation-status").textContent=automation?.available ?
      automation.trigger ? `${l(["iot_disabled","autoTemp","autoHumidity","autoRed","autoNetwork"][automation.trigger])} · ${l("autoFires")} ${automation.fires}` : l("iot_disabled") : l("not_implemented");
  })();
  try { await peripheralRequest; } finally { peripheralRequest=null; }
}

async function refreshGame() {
  if (gameRequest) return gameRequest;
  gameRequest = (async () => {
    const live = snapshot?.status.mode === "firmware";
    const [data,display] = live ? await Promise.all([api("iot/peripherals").catch(() => null),
      api("display/status").catch(() => null)]) : [null,null];
    if (page !== "games") return;
    const game = data?.game;
    $("game-status").textContent = l(game ? "gameState"+game.state : data?.supported ? "iotWaiting" :
      data?.online === false ? "iotOffline" : "iotUnavailable");
    $("game-controls").disabled = !game || !display?.online || !!display.pending || gameCommandPending;
    for (const button of document.querySelectorAll("[data-game-new]")) button.hidden=!data?.control;
    $("game-controls").querySelector('[data-game="4"]').disabled = ![2,3].includes(game?.state);
    detail("game-values",game ? [[l("gameScore"),String(game.score)],[l("gameHigh"),`Trail ${game.trail_high} · Loop ${game.loop_high}`]] : []);
    drawDisplayCanvas("game-preview",game?.state && display?.render?.power ? display.render.columns : null);
  })();
  try { await gameRequest; } finally { gameRequest=null; }
}
function displayUpstreams(config) {
  const form = $("upstream-form");
  form.elements.source.value = config.source;
  form.elements.primary.value = config.primary ?? "";
  form.elements.secondary.value = config.secondary ?? "";
  $("effective-upstreams").textContent =
    [config.effective_primary, config.effective_secondary].filter(Boolean).join(" · ") || "N/A";
  toggleUpstreamInputs();
}
function toggleUpstreamInputs() {
  const columns = $("upstream-form").elements;
  const manual = columns.source.value === "manual";
  columns.primary.disabled = columns.secondary.disabled = !manual;
  columns.primary.required = manual;
}
function renderDnsStats(dns) {
  if (!dns) return;
  $("toggle-dns").textContent = l(dns.enabled ? "disableDNS" : "enableDNS");
  $("resume-dns").hidden = dns.paused_s === 0;
  detail("dns-detail", [["total", fmt(dns.total)], ["blocked", fmt(dns.blocked)], ["cacheHits", fmt(dns.cache_hits)],
    ["errors", fmt(dns.upstream_errors)], ["cacheUsage", fmt(dns.cache_entries) + " / " + fmt(dns.cache_capacity)],
    ["cacheMemory", size(dns.cache_bytes)], ["listener", l(dns.listening ? "active" : "offline")],
    ["upstream", [l(dns.upstream), dns.upstream_ip, dns.cache_only ? l("cacheOnly") : null].filter(Boolean).join(" · ")],
    ["pausedFor", dns.paused_s ? dur(dns.paused_s) : "—"]]);
  table("dns-clients", ["deviceIP","total","blocked"], dns.clients.map((item) => [item.ip, fmt(item.total), fmt(item.blocked)]));
}
async function refreshQueries() {
  const data = await api("dns/queries");
  if (page !== "queries") return;
  queryItems = data.items;
  renderQueryLog();
}
function renderQueryLog() {
  const select = $("query-device");
  const selected = select.value;
  const ips = [...new Set(queryItems.map((item) => item.client_ip).filter(Boolean))].sort();
  const all = node("option", l("allClients"));
  all.value = "";
  const options = ips.map((ip) => {
    const option = node("option", ip);
    option.value = ip;
    return option;
  });
  if (select.options.length !== options.length + 1 || select.options[0]?.textContent !== all.textContent ||
      ips.some((ip, index) => select.options[index + 1]?.value !== ip)) {
    select.replaceChildren(all, ...options);
    select.value = ips.includes(selected) ? selected : "";
  }
  const text = $("query-search").value.trim().toLowerCase();
  const seconds = Number($("query-range").value);
  const uptime = snapshot?.status.uptime_s ?? 0;
  const rows = queryItems.filter((item) =>
    item.domain.includes(text) && (!select.value || item.client_ip === select.value) &&
    (!seconds || uptime - item.uptime_s <= seconds));
  table("query-table", ["domain","deviceIP","type","result","latency","clock"], rows.map((item) =>
    [item.domain, item.client_ip, item.type, l(item.result === "blocked" ? "deny" : item.result), fmt(item.latency_ms), dur(item.uptime_s)]));
}
function renderRules() {
  if (!rules) return;
  const search = $("rule-search").value.trim().toLowerCase();
  const rows = ["allow", "deny", "built_in"].flatMap((bucket) => rules[bucket]
    .filter((item) => item.domain.includes(search)).map((item) => {
      const remove = node("button", l("remove"), "outline");
      remove.type = "button";
      remove.setAttribute("aria-label", l("remove") + " " + item.domain);
      remove.addEventListener("click", () => action(remove, "rules-msg", async () => {
        rules = await api("dns/" + (bucket === "allow" ? "whitelist" : "blacklist"), {...item, operation:"remove"});
        renderRules();
      }));
      return [item.domain, l(bucket), l(item.mode), bucket === "built_in" ? "—" : remove];
    }));
  table("rules-table", ["domain","list","match","remove"], rows);
  const imported = fmt(rules.imported_count);
  detail("rules-summary", [["importedRules", rules.compact_active ? imported : imported + " / " + fmt(rules.import_limit)],
    ["indexMemory", size(rules.indexed_bytes)], ["listPreview", fmt(rules.built_in.length)],
    ["compactBudget", size(rules.compact_bytes_limit)], ["compactMode", rules.compact_active ? "TCI1" : "TXT"]]);
  $("empty-rule-help").hidden = Boolean(rules.imported_count || rules.deny.length);
  $("rollback-list").hidden = !rules.compact_active;
}
function closeNav() {
  $("sidebar").classList.remove("open");
  $("menu").setAttribute("aria-expanded", "false");
}
async function navigate() {
  if (!session?.authenticated) return;
  endVision();
  page = location.hash.slice(1);
  if (!routes.has(page) || (page === "sim" && session.mode !== "simulation")) page = "overview";
  const visited = page;
  closeNav();
  renderNavigation();
  $("page-title").textContent = $("crumb").textContent = l(page);
  $("page-context").textContent = snapshot?.status.hostname ?? "TOTET Hub";
  $("page-subtitle").textContent = page === "overview" ? l("overviewNote") : "";
  const sections = [...document.querySelectorAll("[data-page]")];
  const target = sections.find((section) => section.dataset.page === (vPages.includes(page)?"vision":page));
  const unsupported = !target || (snapshot && snapshot.status.modules[moduleFor[page]] === "not_implemented");
  sections.forEach((section) => { section.hidden = section !== target || unsupported; });
  $("unavailable").hidden = !unsupported;
  renderStatus();
  if (visited === "dns-setup") renderDnsSetup();
  if (unsupported || !snapshot) return;
  const {status, dns, devices} = snapshot;
  try {
    if(vPages.includes(visited)){ startVision(); return; }
    switch (visited) {
      case "dns-setup":
        if (status.mode === "firmware" && dns) {
          dnsSetupPolicy = await api("dns/blocklist").catch(() => null);
          if (page === visited) renderDnsSetup();
        }
        break;
      case "display": await refreshDisplay(); break;
      case "peripherals": await refreshPeripherals(); break;
      case "games": await refreshGame(); break;
      case "dns": {
        const config = await api("dns/upstreams");
        if (page === visited) displayUpstreams(config);
        break;
      }
      case "queries":
        await refreshQueries();
        break;
      case "blocks":
        rules = await api("dns/blocklist");
        if (page === visited) renderRules();
        break;
      case "devices":
        table("devices-table", ["name","IP","state"], devices?.items.map((item) => [item.name, item.ip, statusMark(item.status)]));
        break;
      case "logs": {
        const data = await api("logs");
        if (page === visited) table("logs-table", ["clock","event"], data.items.map((item) => [dur(item.uptime_s), l(item.event)]));
        break;
      }
      case "settings": {
        const config = await api("config");
        if (page !== visited) return;
        const fields = $("config-form").elements;
        fields.hostname.value = config.hostname;
        fields.wifi_ssid.value = selectedSsid ?? config.wifi_ssid;
        selectedSsid = null;
        fields.dns_logging.checked = config.dns_logging;
        $("logging-setting").hidden = snapshot.status.modules.dns === "not_implemented";
        break;
      }
      case "storage": {
        const data = await api("storage/status");
        if (page === visited) detail("storage-detail", [["flash", size(status.flash_app_bytes) + " / " + size(status.flash_total_bytes)], [l("settings"), data.config]]);
        break;
      }
      case "sim": {
        const data = await api("simulation/scenario");
        if (page === visited) document.querySelectorAll("[data-scenario]").forEach((button) => {
          button.setAttribute("aria-pressed", String(button.dataset.scenario === data.scenario));
        });
        break;
      }
      case "about":
        detail("about-detail", [["version", "v" + status.version], ["Hostname", status.hostname], ["resetReason", status.reset_reason]]);
        break;
      case "wifi": {
        const data = await api("wifi/scan");
        if (page === visited) renderNetworks(data.items);
        break;
      }
    }
  } catch {
    if (session?.authenticated) $("connection-error").hidden = false;
  }
}
async function action(button, feedbackId, handler, success = "done") {
  if (button.disabled) return;
  button.disabled = true;
  const feedback = $(feedbackId);
  feedback.textContent = "";
  try {
    const result = await handler();
    feedback.textContent = result ?? (success ? l(success) : "");
  } catch (error) {
    feedback.textContent = l(labels[error.message] ? error.message : "request_failed");
  } finally { button.disabled = false; }
}
function renderNetworks(items) {
  table("wifi-table", ["SSID", "BSSID", "rssi", "channel", "security", "selectNetwork"], items.map((item) => {
    const button = node("button", l("selectNetwork"), "outline");
    button.type = "button";
    button.addEventListener("click", () => {
      selectedSsid = item.ssid;
      location.hash = "settings";
    });
    return [item.ssid, item.bssid, item.rssi_dbm + " dBm", item.channel, item.security, button];
  }));
}
function setup() {
  document.querySelectorAll("[data-icon]").forEach((element) => element.append(icon(element.dataset.icon)));
  localize();
  $("language").addEventListener("click", () => {
    lang = lang === "vi" ? "en" : "vi";
    localStorage.setItem("totet-lang", lang);
    localize();
    if (session?.authenticated) void navigate();
    else if (session) showAuth();
  });
  $("theme").addEventListener("click", () => {
    theme = theme === "dark" ? "light" : "dark";
    localStorage.setItem("totet-theme", theme);
    localize();
  });
  $("menu").addEventListener("click", () => {
    const open = $("sidebar").classList.toggle("open");
    $("menu").setAttribute("aria-expanded", String(open));
    if (open) $("nav").querySelector("a")?.focus();
  });
  window.addEventListener("keydown", (event) => {
    if (event.key === "Escape" && $("sidebar").classList.contains("open")) { closeNav(); $("menu").focus(); }
  });
  $("retry").addEventListener("click", () => { void bootstrap(); });
  $("refresh").addEventListener("click", async () => { await refresh(); if (page !== "settings") await navigate(); });
  window.addEventListener("hashchange", () => { void navigate(); $("content").focus({preventScroll:true}); });
  setInterval(() => { if (document.visibilityState === "visible") void refresh(); }, 5000);
  document.addEventListener("visibilitychange", () => {
    if (document.visibilityState === "visible") void refresh();
  });
  new ResizeObserver(() => { if (page === "overview" && snapshot) chart(snapshot.dns); }).observe($("traffic-chart"));
  $("auth-form").addEventListener("submit", (event) => {
    event.preventDefault();
    void action(event.submitter, "auth-msg", async () => {
      const password = event.currentTarget.elements.password.value;
      const bytes = new TextEncoder().encode(password).length;
      if (bytes < 12 || bytes > 64) throw new Error("invalid_input");
      await api(session.setup_required ? "auth/setup" : "auth/login", {password});
      $("auth-form").reset();
      await bootstrap();
    }, null);
  });
  for (const hours of [12, 24]) $("range-" + hours).addEventListener("click", () => {
    range = hours;
    for (const option of [12, 24]) $("range-" + option).setAttribute("aria-pressed", String(option === range));
    chart(snapshot?.dns);
  });
  $("query-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const data = Object.fromEntries(new FormData(event.currentTarget));
    void action(event.submitter, "dns-result", async () => {
      const item = await api("simulation/query", data);
      await refresh(); await navigate();
      return item.domain + " · " + (item.result === "blocked" ? l("deny") : l(item.result));
    });
  });
  $("toggle-dns").addEventListener("click", (event) => void action(event.currentTarget, "dns-result", async () => {
    await api("config", {dns_enabled:!snapshot.dns.enabled});
    await refresh();
  }));
  $("upstream-form").elements.source.addEventListener("change", toggleUpstreamInputs);
  $("upstream-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const fields = event.currentTarget.elements;
    const source = fields.source.value;
    const manual = source === "manual";
    const payload = {source, primary: manual ? fields.primary.value.trim() || null : null,
      secondary: manual ? fields.secondary.value.trim() || null : null};
    void action(event.submitter, "upstream-feedback", async () => {
      displayUpstreams(await api("dns/upstreams", payload));
      await refresh();
    });
  });
  $("quick-dns").addEventListener("click", (event) => void action(event.currentTarget, "quick-feedback", async () => {
    await api("config", {dns_enabled:!snapshot.dns.enabled});
    await refresh();
  }));
  $("pause-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const seconds = Number(event.currentTarget.elements.seconds.value);
    void action(event.submitter, "dns-result", async () => {
      await api("dns/pause", {seconds});
      await refresh();
    });
  });
  $("resume-dns").addEventListener("click", (event) => void action(event.currentTarget, "dns-result", async () => {
    await api("dns/pause", {seconds:0});
    await refresh();
  }));
  $("clear-cache").addEventListener("click", (event) => void action(event.currentTarget, "dns-result", async () => {
    await api("dns/cache/clear", {});
    await refresh();
  }));
  $("query-search").addEventListener("input", renderQueryLog);
  $("query-device").addEventListener("change", renderQueryLog);
  $("query-range").addEventListener("change", renderQueryLog);
  $("rollback-list").addEventListener("click", (event) => void action(event.currentTarget, "rules-msg", async () => {
    rules = await api("dns/blocklist/rollback", {});
    renderRules();
  }));
  $("import-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const file = event.currentTarget.elements.file.files[0];
    if (!file) return;
    void action(event.submitter, "rules-msg", async () => {
      const compact = file.name.toLowerCase().endsWith(".tci");
      if (file.size > (compact ? rules.compact_bytes_limit : rules.import_bytes_limit)) throw new Error("tooLarge");
      rules = await api(compact ? "dns/blocklist/compact" : "dns/blocklist/update", file,
                        compact ? "application/octet-stream" : "text/plain");
      renderRules();
    });
  });
  $("rule-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const {bucket, ...item} = Object.fromEntries(new FormData(event.currentTarget));
    void action(event.submitter, "rules-msg", async () => {
      rules = await api("dns/" + bucket, item);
      renderRules();
    });
  });
  $("rule-search").addEventListener("input", renderRules);
  $("dns-direct-select").addEventListener("click", () => {
    $("dns-direct-command").focus();
    $("dns-direct-command").select();
  });
  $("dns-client-evidence").addEventListener("change", async (event) => {
    const [file] = event.target.files;
    try {
      if (!file || file.size > 4096) throw new Error("size");
      const info = JSON.parse((await file.text()).replace(/^\uFEFF/,""));
      if (info.schema !== "totet-windows-dns-v1" || typeof info.capturedAt !== "string" ||
          !/^(?:\d{1,3}\.){3}\d{1,3}$/.test(info.hub) ||
          (info.defaultResolver && !/^[0-9a-f:.%]{2,64}$/i.test(info.defaultResolver))) throw new Error("schema");
      dnsClientEvidence = info;
      renderDnsSetup();
    } catch {
      dnsClientEvidence = null;
      $("dns-client-status").textContent = l("dnsClientInvalid");
    }
  });
  $("display-mode").append(...displayModes.map((mode,index) => new Option(mode,index)));
  for (const id of ["env-unit","env-high","env-low-h","env-high-h"]) {
    $(id).addEventListener("change",() => showPeripherals(peripheralState));
  }
  async function sendRgb(values) {
    try {
      await api("iot/rgb",values);
      await new Promise(resolve => setTimeout(resolve,120));
      await refreshPeripherals();
    } catch { $("rgb-status").textContent=l("request_failed"); }
  }
  $("rgb-form").addEventListener("submit",event => {
    event.preventDefault();
    const f=event.currentTarget.elements;
    if (!f.wired.checked) { $("rgb-status").textContent=l("rgbConfirm"); return; }
    const color=f.color.value.slice(1).match(/../g).map(value => parseInt(value,16));
    void sendRgb({wired:true,color,mode:Number(f.mode.value),brightness:Number(f.brightness.value),seconds:Number(f.seconds.value)});
  });
  $("rgb-off").addEventListener("click",() => void sendRgb({mode:0}));
  const automationForm=$("automation-form");
  automationForm.elements.trigger.addEventListener("change",() => {
    const trigger=Number(automationForm.elements.trigger.value), threshold=automationForm.elements.threshold;
    $("automation-threshold").hidden=trigger>2;
    threshold.disabled=trigger>2;
    threshold.max=trigger===1 ? 60 : 100;
    if (trigger<=2) threshold.value=trigger===1 ? 30 : 75;
  });
  const saveRule=async values => {
    try { await api("iot/automation",values); $("automation-status").textContent=l("autoQueued"); }
    catch { $("automation-status").textContent=l("request_failed"); }
  };
  automationForm.addEventListener("submit",event => {
    event.preventDefault();
    const f=automationForm.elements, trigger=Number(f.trigger.value);

    const color=f.color.value.slice(1).match(/.{2}/g).map(part=>parseInt(part,16));
    void saveRule({trigger,wired:false,color,threshold:trigger<=2 ? Math.round(10*Number(f.threshold.value)) : 0,
      brightness:Number(f.brightness.value),seconds:Number(f.seconds.value),view:Number(f.view.value)});
  });
  $("automation-off").addEventListener("click",() => void saveRule({trigger:0}));
  async function sendIot(command) {
    if (iotCommandPending) return;
    const feedback=$("iot-config-message");
    if (command[0]===1 && command[2] && !$("iot-wired").checked) {
      feedback.textContent=l("iotWiring"); return;
    }
    iotCommandPending=true;
    $("iot-config-controls").disabled=true;
    try {
      await api("iot/config",{command,wired:$("iot-wired").checked});
      feedback.textContent="UART · pending ACK";
      for (let i=0;i<10;++i) {
        await new Promise(resolve=>setTimeout(resolve,150));
        const status=await api("display/status");
        if (!status.pending) { feedback.textContent=status.result; break; }
      }
    } catch { feedback.textContent=l("request_failed"); }
    finally { iotCommandPending=false; await refreshPeripherals(); }
  }
  for (const button of document.querySelectorAll("[data-iot-enable]")) button.onclick=()=>
    void sendIot([1,Number($("iot-driver").value),Number(button.dataset.iotEnable)]);
  for (const button of document.querySelectorAll("[data-iot-command]")) button.onclick=()=>
    void sendIot([Number(button.dataset.iotCommand)]);
  $("iot-view-apply").onclick=()=>void sendIot([6,Number($("iot-view").value)]);
  $("iot-axis").addEventListener("submit",event=>{
    event.preventDefault();
    const values=new FormData(event.currentTarget);
    const split=n=>[n>>8,n&255];
    const raw=["low","center","high","deadzone"].flatMap(key=>split(Number(values.get(key))));
    void sendIot([2,Number(values.get("axis")),...raw,Number(values.get("sensitivity")),Number(values.has("invert"))]);
  });
  for (const button of document.querySelectorAll("[data-game]")) button.addEventListener("click",async () => {
    if (gameCommandPending) return;
    gameCommandPending=true;
    $("game-controls").disabled=true;
    const command=Number(button.dataset.game);
    const feedback=$("game-message");
    try {
      await api("iot/game",{command:[command,command===2 || command===3 || command>=5 ? Number($("game-level").value) : 0]});
      feedback.textContent="UART · pending ACK";
      for (let i=0;i<10;++i) {
        await new Promise(resolve => setTimeout(resolve,150));
        const status=await api("display/status");
        if (!status.pending) { feedback.textContent=status.result; break; }
        if (i===9) feedback.textContent=l("iotWaiting");
      }
    } catch { feedback.textContent=l("request_failed"); }
    finally { gameCommandPending=false; await refreshGame(); }
  });
  setInterval(() => {
    if (!session?.authenticated || document.hidden) return;
    if (page==="games") void refreshGame();
  },1500);
  async function sendDisplay(command,value,revision) {
    const feedback = $("display-message");
    try {
      await api("display/command",{command,value,revision});
      feedback.textContent = "UART · pending ACK";
      if (command === "orientation") displayOrientationPending = true;
      if (command === "mapping" || command === "pixels") displayEditorDirty = false;
    } catch (error) { feedback.textContent = l(labels[error.message] ? error.message : "request_failed"); }
    await refreshDisplay();
  }
  for (const input of document.querySelectorAll("[data-display]")) input.addEventListener("change", () => {
    if (input.checkValidity()) void sendDisplay(input.dataset.display,input.type === "checkbox" ? input.checked : Number(input.value));
  });
  $("display-text-form").addEventListener("submit", event => { event.preventDefault(); void sendDisplay("text",$("display-text").value); });
  $("display-text").addEventListener("input", () => { displayPreviewStart=performance.now(); });
  function readBitmap() {
    const bitmap = Array(32).fill(0);
    [...$("display-pixels").children].forEach((button,i) => {
      if (button.getAttribute("aria-pressed") === "true") bitmap[i%32] |= 1<<(i>>5);
    });
    return bitmap;
  }
  $("display-save-pixels").addEventListener("click", () => {
    if (displayState?.online) void sendDisplay("pixels",readBitmap(),displayEditorRevision);
  });
  function showTimeline() {
    $("display-frame-count").textContent = `${displayFrames.length} / 3`;
    $("display-add-frame").disabled = displayFrames.length === 3;
    $("display-update-frame").disabled = displayFrameSelected < 0;
    $("display-save-frames").disabled = !displayFrames.length;
    $("display-timeline").replaceChildren(...displayFrames.map((frame,index) => {
      const row = node("div"), select = node("button",`#${index+1}`), time = node("input");
      select.type="button";
      select.setAttribute("aria-pressed",index===displayFrameSelected);
      select.disabled = !displayState?.online;
      select.onclick = () => {
        displayFrameSelected=index;
        displayEditorDirty=true;
        [...$("display-pixels").children].forEach((button,i) =>
          button.setAttribute("aria-pressed",!!(frame.columns[i%32] & (1<<(i>>5)))));
        showTimeline();
      };
      time.type="number"; time.min=100; time.max=10000; time.value=frame.duration_ms;
      const label=node("label",l("displayDuration"));
      label.append(time);
      time.onchange = () => {
        if (time.checkValidity() && time.value) frame.duration_ms=Number(time.value);
        time.value=frame.duration_ms;
      };
      const duplicate=node("button",l("displayCopyFrame")), remove=node("button",l("displayDeleteFrame"));
      duplicate.type=remove.type="button";
      duplicate.disabled=displayFrames.length===3;
      duplicate.onclick=() => {
        displayFrames.splice(index+1,0,{columns:[...frame.columns],duration_ms:frame.duration_ms});
        if (displayFrameSelected>index) ++displayFrameSelected;
        showTimeline();
      };
      remove.onclick=() => {
        displayFrames.splice(index,1);
        if (displayFrameSelected===index) displayFrameSelected=-1;
        else if (displayFrameSelected>index) --displayFrameSelected;
        showTimeline();
      };
      row.append(select,label,duplicate,remove);
      return row;
    }));
  }
  $("display-add-frame").addEventListener("click", () => {
    if (displayFrames.length < 3) {
      displayFrames.push({columns:readBitmap(),duration_ms:300});
      displayFrameSelected=displayFrames.length-1;
    }
    $("display-preview-source").value="frames";
    displayPreviewStart=performance.now();
    showTimeline();
  });
  $("display-update-frame").addEventListener("click", () => {
    if (displayFrames[displayFrameSelected]) displayFrames[displayFrameSelected].columns=readBitmap();
  });
  $("display-clear-frames").addEventListener("click", () => {
    displayFrames.length = 0;
    displayFrameSelected=-1;
    showTimeline();
  });
  $("display-save-frames").addEventListener("click", () => {
    if (!displayState?.online || !displayFrames.length) return;
    if (displayState.capabilities & 0x20) {
      void sendDisplay("timeline",displayFrames,displayState.revision);
    } else {
      void sendDisplay("playlist",displayFrames.map(frame => frame.columns),displayState.revision);
    }
  });
  showTimeline();
  for (const id of ["display-rotation","display-mirror","display-order","display-fps"]) {
    $(id).addEventListener("input", () => { displayOrientationDirty=true; });
  }
  $("display-order").addEventListener("input", event => {
    event.target.setAttribute("aria-invalid",!validDisplayOrder(event.target.value));
  });
  $("display-save-orientation").addEventListener("click", () => {
    const orientation=readDisplayOrientation();
    if (orientation) void sendDisplay("orientation",orientation,displayState.revision);
    else $("display-message").textContent=l("invalid_input");
  });
  $("display-preview-source").addEventListener("change", () => { displayPreviewStart=performance.now(); });
  $("display-pattern").addEventListener("change", () => {
    $("display-preview-source").value="diagnostic";
    displayPreviewStart=performance.now();
  });
  $("display-run-diagnostic").onclick = () => void sendDisplay("diagnostic",[Number($("display-pattern").value)],displayState.revision);
  $("display-stop-diagnostic").onclick = () => void sendDisplay("diagnostic",[0],displayState.revision);
  const fontGrid=$("display-font-pixels"), glyphInput=$("display-glyph");
  function showGlyph() {
    const columns=displayGlyph(glyphInput.value);
    [...fontGrid.children].forEach((button,i) => button.setAttribute("aria-pressed",!!(columns[i%3] & (1<<(i/3|0)))));
  }
  for (let i=0; i<15; ++i) {
    const button=node("button");
    button.type="button";
    button.setAttribute("aria-label",`${i%3+1},${(i/3|0)+1}`);
    button.onclick=() => {
      const key=glyphInput.value.toUpperCase();
      if (!/^[!-~]$/.test(key)) return;
      const columns=[...displayGlyph(key)];
      columns[i%3] ^= 1<<(i/3|0);
      displayGlyphDrafts.set(key,columns);
      showGlyph();
    };
    fontGrid.append(button);
  }
  glyphInput.oninput=showGlyph;
  function saveGlyph(enable) {
    const key=glyphInput.value.toUpperCase();
    if (!/^[!-~]$/.test(key)) { $("display-message").textContent=l("invalid_input"); return; }
    void sendDisplay("glyph",[key.charCodeAt(0),Number(enable),...displayGlyph(key)],displayState.revision);
    if (!enable) { displayGlyphDrafts.delete(key); showGlyph(); }
  }
  $("display-save-glyph").onclick=() => saveGlyph(true);
  $("display-reset-glyph").onclick=() => saveGlyph(false);
  showGlyph();
  startDisplayPreview();
  $("display-save-mapping").addEventListener("click", () => {
    if (!displayState?.online) return;
    const mapping = [...$("display-mapping").querySelectorAll("select")].map(select => Number(select.value));
    void sendDisplay("mapping",mapping,displayEditorRevision);
  });
  $("display-export").addEventListener("click", () => {
    if (!displayState?.online) return;
    const {mode,brightness,speed,power,text,mapping,pixels} = displayState;
    const blob = new Blob([JSON.stringify({format:"totet-display-preset-1",mode,brightness,speed,power,text,mapping,pixels},null,2)],{type:"application/json"});
    const url = URL.createObjectURL(blob);
    const link = node("a");
    link.download = "totet-display-preset.json"; link.href = url; link.click();
    setTimeout(() => URL.revokeObjectURL(url),1000);
  });
  $("display-import").addEventListener("change", async event => {
    const [file] = event.target.files;
    if (!file || !displayState?.online) return;
    try {
      if (file.size > 4096) throw new Error("size");
      const preset = JSON.parse(await file.text());
      if (preset.format !== "totet-display-preset-1") throw new Error("format");
      await sendDisplay("preset",preset,displayState.revision);
    } catch { $("display-message").textContent = l("invalid_input"); }
    finally { event.target.value = ""; }
  });
  $("config-form").addEventListener("submit", (event) => {
    event.preventDefault();
    const f = event.currentTarget.elements;
    const data = {hostname:f.hostname.value, wifi_ssid:f.wifi_ssid.value};
    if (!$("logging-setting").hidden) data.dns_logging = f.dns_logging.checked;
    if (f.wifi_password.value || f.open_wifi.checked) data.wifi_password = f.wifi_password.value;
    void action(event.submitter, "config-msg", async () => {
      const result = await api("config", data);
      f.wifi_password.value = ""; f.open_wifi.checked = false;
      if (result.wifi_trial) return l("wifiTrial");
      await refresh();
    }, "saved");
  });
  $("factory-reset").addEventListener("click", (event) => {
    if (window.confirm(l("confirmReset"))) void action(event.currentTarget, "config-msg", async () => {
      await api("system/reset", {confirm:true}); await bootstrap();
    }, null);
  });
  $("logout").addEventListener("click", async () => {
    try { await api("auth/logout", {}); await bootstrap(); }
    catch { $("connection-error").hidden = false; }
  });
  $("scan").addEventListener("click", (event) => void action(event.currentTarget, "scan-msg", async () => {
    $("scan-msg").textContent = l("scanning");
    let data = await api("wifi/scan", {});
    for (let wait = 0; data.in_progress && wait < 15; wait++) {
      await new Promise((resolve) => setTimeout(resolve, 400));
      data = await api("wifi/scan");
    }
    if (data.in_progress) throw new Error("request_failed");
    renderNetworks(data.items);
  }));
  document.querySelectorAll("[data-scenario]").forEach((button) => button.addEventListener("click", () => {
    void action(button, "sim-msg", async () => {
      await api("simulation/scenario", {scenario:button.dataset.scenario});
      await refresh(); await navigate();
    });
  }));
  $("demo-reset").addEventListener("click", (event) => void action(event.currentTarget, "sim-msg", async () => {
    await api("simulation/reset", {}); await refresh(); await navigate();
  }));
  void bootstrap();
}
const vPages = ["camera","vision","models","bench","dataset"];
const vNames = ["Tắt","Chuyển động","Color Lab","Khuôn mặt","Người","Mèo","Chó","Bàn tay","Cử chỉ","Vị trí QR","Khối sáng · hình dạng"];
const vId = name => $("v-"+name);
const vNum = name => Number(vId(name).value);
const vCmd = (command,data={}) => api("vision/control",{command,...data});
let vGeneration=0,vTimer,vBitmap,vPhoto,vPhotoId,vFrozen=false,vDrag,vDevice="",vLast;
const vCatalog=[["espdet_pico_224_224_cat", 498576, "1×224×224×3", 5, "RAM_CANDIDATE", "120.3"], ["espdet_pico_416_416_cat", 498560, "1×416×416×3", null, "NO_ADAPTER", null], ["coco_detect_yolo11n_320_s8_v1", 2858512, "1×320×320×3", null, "BLOCKED_STORAGE", null], ["coco_detect_yolo11n_s8_v1", 2855792, "1×640×640×3", null, "BLOCKED_STORAGE", null], ["coco_pose_yolo11n_pose_s8_v1", 3117600, "1×640×640×3", null, "BLOCKED_STORAGE", null], ["coco_pose_yolo11n_pose_s8_v2", 3117728, "1×640×640×3", null, "BLOCKED_STORAGE", null], ["coco_seg_yolo11n_seg_s8_v1", 3131808, "1×640×640×3", null, "BLOCKED_STORAGE", null], ["espdet_pico_224_224_dog", 500064, "1×224×224×3", 6, "RAM_CANDIDATE", "121.0"], ["espdet_pico_416_416_dog", 500000, "1×416×416×3", null, "NO_ADAPTER", null], ["espdet_pico_224_224_hand", 497184, "1×224×224×3", 7, "RAM_CANDIDATE", "120.1"], ["mobilenetv2_0_5_128_128_gesture", 787296, "1×128×128×3", 8, "RAM_ONLY", "69.2"], ["espdet_pico_224_224_face", 480384, "1×224×224×3", 3, "EMBED_CANDIDATE", "129.4"], ["espdet_pico_416_416_face", 499312, "1×416×416×3", null, "NO_ADAPTER", null], ["human_face_detect_mnp_s8_v1", 129968, "1×48×48×3", null, "NO_ADAPTER", null], ["human_face_detect_msr_s8_v1", 61168, "1×120×160×3", null, "NO_ADAPTER", null], ["human_face_feat_mbf_s8_v1", 3522784, "1×112×112×3", null, "BLOCKED_STORAGE", null], ["human_face_feat_mfn_s8_v1", 1295168, "1×112×112×3", null, "BLOCKED_STORAGE", null], ["imagenet_cls_mobilenetv2_s8_v1", 3612288, "1×224×224×3", null, "BLOCKED_STORAGE", null], ["pedestrian_detect_pico_s8_v1", 435328, "1×224×224×3", 4, "RAM_CANDIDATE", "113.3"], ["person_reid_feat_osn_s8_v1", 371152, "1×192×96×3", null, "NO_ADAPTER", null], ["yolo26n_512_s8_s3", 3073040, "1×512×512×3", null, "BLOCKED_STORAGE", null], ["yolo26n_640_s8_s3", 3072208, "1×640×640×3", null, "BLOCKED_STORAGE", null], ["person_detection", 300568, "1×96×96×1", null, "HOST_ONLY", null], ["hello_world", 2488, "1×1", null, "HOST_ONLY", null], ["micro_speech", 18800, "1×1960", null, "HOST_ONLY", null]];

function clearPreview(){
  vBitmap?.close();vBitmap=null;vPhoto=null;vFrozen=false;vLast=null;
  vId("canvas").getContext("2d").clearRect(0,0,vId("canvas").width,vId("canvas").height);
  for(const key of ["label","image","save"])vId(key).disabled=true;
  for(const key of ["color","detections","caption","report"])vId(key).textContent="";
  vId("freeze").textContent="Giữ ảnh";
}
function endVision(){
  vGeneration++;clearTimeout(vTimer);clearPreview();
}
function vRoi(){
  return Object.fromEntries(["x","y","w","h"].map(k=>[k,vNum(k)]));
}
function drawPreview(){
  if(!vBitmap)return;
  const c=vId("canvas"),g=c.getContext("2d");
  c.width=vBitmap.width;c.height=vBitmap.height;
  g.drawImage(vBitmap,0,0);
  const {x,y,w,h}=vRoi();
  if(["vision","dataset"].includes(page)){
    g.strokeStyle="#ffcd55";g.setLineDash([3,2]);g.strokeRect(x*c.width/100,y*c.height/100,w*c.width/100,h*c.height/100);
    g.setLineDash([]);
  }
  for(const d of vLast??[]){
    const [a,b,z,t]=d.box;
    g.strokeStyle="#50ffb2";g.strokeRect(a,b,z-a+1,t-b+1);
    const label=d.label+(d.label==="QR"?"":" "+Math.round(d.score*100)+"%");
    g.fillStyle="#031f19";g.fillRect(a,Math.max(0,b-12),g.measureText(label).width+4,12);
    g.fillStyle="#fff";g.fillText(label,a+2,Math.max(10,b-2));
  }
}
function visionErrorText(code){
  const labels={
    camera_busy:"Dừng nguồn đang chạy rồi chọn nguồn khác.",lan_route:"Nhập IPv4 của Bridge trên cùng subnet Wi-Fi của MASTER.",
    lan_memory:"Thiếu bộ nhớ dự phòng cho camera LAN.",lan_config:"Kiểm tra khóa ghép nối 32 ký tự và FPS.",
    usb_vbus_unconfirmed:"Cần xác nhận đã kiểm tra nguồn VBUS của cổng native.",
    usb_internal_reserve:"Heap nội dưới 153.304 B khi probe. Xem số đo trong nhật ký USB.",
    usb_psram_reserve:"PSRAM trống cần trên 6.097.152 B khi probe.",
    usb_mode_alloc:"Cấp phát bảng chế độ trong PSRAM thất bại.",
    usb_task_alloc:"Cấp phát tác vụ camera thất bại. Xem khối heap nội trong nhật ký.",
    usb_starting:"USB Host đang khởi tạo.", usb_init_failed:"Khởi tạo USB lỗi. Xem bước và mã ESP trong nhật ký.",
    usb_host_off:"Hãy khởi tạo USB Host trước.",usb_no_descriptor:"Host đang chờ descriptor. Xem tín hiệu attach trong nhật ký.",
    usb_no_uvc:"Đã nhận USB nhưng descriptor thiếu VideoControl.",usb_mode_unsupported:"Chế độ MJPEG hoặc khoảng frame không được hỗ trợ.",
    usb_stream_busy:"Stream đang mở hoặc đang chạy.",vision_unavailable:"Module Vision khởi tạo thất bại.",
    vision_disabled:"Profile firmware này không có Vision.",vision_rejected:"Kiểm tra trạng thái AI, model và ROI."
  };
  return labels[code] ? labels[code]+" ["+code+"]" : code;
}
function renderUsb(s){
  vDevice=[s.connected,s.vid,s.pid,s.usb_log_seq].join("-");
  const select=vId("mode"),old=select.value,options=new Map();
  vId("usb").textContent=s.connected?[s.manufacturer,s.product,"VID/PID "+[s.vid,s.pid].map(n=>n.toString(16).padStart(4,"0")).join("/"),
    "UVC 0x"+s.uvc.toString(16),s.mbps+" Mbit/s",s.declared_ma+" mA khai báo"].join(" · "):"Chưa thấy webcam";
  vId("desc").textContent=s.modes.map(m=>{
    const times=new Set(m.intervals.filter(Boolean));
    if(m.max){
      times.add(m.min);times.add(m.max);
      for(const t of [2000000,1000000])if(t>=m.min&&t<=m.max&&(!m.step||(t-m.min)%m.step===0))times.add(t);
    }
    if(m.format==="MJPEG"&&((m.w===160&&m.h===120)||(m.w===320&&m.h===240)))
      for(const t of times)if(t>=666666&&t<=1e7)options.set([m.w,m.h,t].join(","),[m.w,m.h,t]);
    return m.format+" "+m.w+"×"+m.h+" · "+[...times].map(t=>(1e7/t).toFixed(1)).join(", ")+" FPS";
  }).join("\n");
  select.replaceChildren();
  for(const [k,[w,h,t]] of [...options].sort((a,b)=>a[1][0]-b[1][0]||b[1][2]-a[1][2]))
    select.add(new Option(w+"×"+h+" · "+(1e7/t).toFixed(1)+" FPS",k));
  if(options.has(old))select.value=old;
  vId("start").disabled=!options.size||!!s.wanted;
  const st=snapshot.status;
  const boot="Boot "+st.reset_reason+" · uptime "+st.uptime_s+" s · Wi-Fi "+st.wifi.phase+" · IP "+(st.wifi.ip??"—");
  const stages=(s.usb_log??[]).map(e=>e.ms+" ms · "+e.stage+" · "+e.result+" · "+e.value);
  vId("usb-log").textContent=[boot,"Heap nội "+s.internal+" B · DMA "+s.dma_free+" B · khối DMA lớn nhất "+s.dma_largest+" B",...stages].join("\n");
}
const bridgePhases = {
  agent_offline:"Bridge Windows chưa báo trạng thái. Mở EXE và kiểm tra biểu tượng khay.",
  ready:"Bridge sẵn sàng", starting:"MASTER đang mở kết nối lấy ảnh", stopping:"Đang đóng phiên camera cũ",
  stream:"Đang nhận ảnh từ Bridge", webcam_missing:"Chưa thấy webcam USB Jieli",
  webcam_starting:"FFmpeg đang mở webcam Jieli", webcam_no_frames:"Webcam chưa trả gói MJPEG",
  ffmpeg_unavailable:"Không mở được FFmpeg DirectShow",
  port_8765_unavailable:"Bridge không mở được TCP 8765",
  usb_active:"MASTER đang sử dụng nguồn USB trực tiếp",
  lan_wait:"MASTER chưa nhận được frame từ Bridge",
  lan_auth:"Khóa truyền ảnh hoặc đồng hồ của MASTER và laptop không khớp",
  lan_offline:"MASTER không lấy được ảnh qua TCP 8765",
  lan_clock:"MASTER đang chờ đồng bộ giờ", lan_frame:"Frame MJPEG bị từ chối",
  lan_route:"MASTER và Bridge cần ở cùng subnet",
  lan_memory:"MASTER thiếu heap dự phòng", model_rejected:"MASTER từ chối file model",
  model_missing:"Thiếu file model trong kho local", model_digest:"SHA-256 model local không khớp",
  vision_rejected:"MASTER chưa sẵn sàng chạy model"
};
let bridgeIntent = null;
function renderBridge(status){
  bridgeIntent = status;
  vId("bridge-start").disabled=!!status.wanted;
  vId("bridge-stop").disabled=!status.wanted;
  vId("bridge-model").value=String(status.model??0);
  vId("bridge-status").textContent=bridgePhases[status.phase]??("Bridge · "+status.phase);
}
function renderVision(s){
  vId("state").textContent=({off:"Camera đã tắt",lan_wait:"Chờ ảnh từ Bridge",lan_offline:"Bridge offline",lan_clock:"Chờ đồng bộ đồng hồ MASTER",lan_auth:"Sai khóa hoặc lệch giờ Bridge",lan_frame:"Frame MJPEG không hợp lệ",lan_route:"Bridge ngoài subnet Wi-Fi",lan_memory:"Thiếu RAM dự phòng",init_retry:"Khởi tạo lỗi · xem nhật ký USB rồi thử lại",descriptor_error:"Có sự kiện USB · lỗi đọc descriptor",no_uvc:"Đã nhận thiết bị USB thiếu VideoControl",waiting_usb:"Host sẵn sàng · chờ thiết bị hoàn tất enumeration",connected:"Đã nhận camera",offline:"Mất kết nối camera",stream:"Đang thu ảnh",stopped:"Đã dừng",retry_limit:"Đã dừng sau 3 lần lỗi",ai_reserve:"Dừng AI để giữ RAM",decode_failed:"Không giải mã được ảnh",open_failed:"Không mở được MJPEG",reserve:"Thiếu bộ nhớ dự phòng"}[s.state]??s.state)+" · "+(s.source==="lan"?"LAN":"USB")+" · "+vNames[s.selected]+(s.rule?" · LED bật":"");
  vId("fps").textContent=s.fps.toFixed(1)+" FPS · AI "+s.ai_fps.toFixed(1)+" FPS · #"+s.seq+" · bỏ "+s.drops;
  vId("color").textContent=s.rgb?"ROI · RGB "+s.rgb.join(" / ")+" · HSV "+s.hsv.join(" / ")+" · "+s.hex+" · Track "+(s.track||"—"):"";
  vId("detections").textContent=s.boxes.map(d=>d.label+(d.label==="QR"?"":" "+Math.round(100*d.score)+"%")).join(" · ");
  vId("storage").textContent="Flash · ESPDet Pico Face 224. PSRAM · "+(s.ram_model?vNames[s.ram_model]:"trống")+
    ". Đang chọn · "+vNames[s.selected]+(s.loaded?" (đã load)":"");
  if(s.wanted && s.source && vId("source").value!==s.source){
    vId("source").value=s.source;
    vId("source").onchange();
  }
  vId("source").disabled=!!s.wanted;
  vId("lan-start").disabled=!!s.wanted;
  vId("start").disabled=!!s.wanted||!vId("mode").value;
  vId("load").disabled=!!(s.loaded||s.busy||s.selected);
  vId("ai").disabled=!s.running;
  for(const opt of vId("model").options) opt.disabled=Number(opt.value)>3&&Number(opt.value)<=8&&Number(opt.value)!==s.ram_model;
  const st=snapshot.status;
  detail("v-stats",[["Heap nội / khối lớn nhất",s.internal+" / "+s.largest+" B"],["PSRAM rảnh",s.psram+" B"],
    ["Flash app",st.flash_app_bytes+" B"],["Lỗi USB / thử lại",s.usb_errors+" / "+s.retries],
    ["Lượt AI trên S3",s.ai_runs??0],["Lỗi Bridge",(s.lan_errors??0)+(s.last_lan_error?" · "+s.last_lan_error:"")],["Heap nội trước / sau khởi tạo",s.model_heap_after?s.model_heap_before+" / "+s.model_heap_after+" B":"—"],["Giải mã + tiền xử lý",s.result_seq?s.pre_us+" µs":"—"],["Inference",s.result_seq?s.run_us+" µs":"—"],
    ["Hậu xử lý",s.result_seq?s.post_us+" µs":"—"],["Từ lúc nhận frame",s.result_seq?s.total_us+" µs":"—"],
    ["DNS",snapshot.dns?.latency_ms==null?"—":snapshot.dns.latency_ms+" ms"],["UART RTT",s.rtt==null?"—":s.rtt+" ms"],["Tác vụ AI bận",s.busy_pct.toFixed(1)+"%"],["Reset",st.reset_reason],["Lệnh LED vào hàng đợi",s.fires]]);
}
async function watchVision(gen){
  if(gen!==vGeneration||!session?.authenticated)return;
  try{
    if(document.visibilityState==="visible"){
      const s=await api("vision/status");
      if(s.state==="disabled"){
        vId("state").textContent="Profile này chưa bật Vision";
        for(const e of document.querySelectorAll(".v-live"))e.disabled=true;
        return;
      }
      if(page==="bench")s.rtt=(await api("display/status")).sample_rtt_ms;
      if(page==="camera"){
        const state=await api("bridge/state");
        if(gen!==vGeneration)return;
        renderBridge(state);
      }
      if(gen!==vGeneration)return;
      renderVision(s);
      if(page==="camera"&&vDevice!==[s.connected,s.vid,s.pid,s.usb_log_seq].join("-")){
        const usb=await api("vision/usb");if(gen!==vGeneration)return;renderUsb(usb);
      }
      if((!s.running||(!s.result_seq&&vId("layer").value==="result"&&page!=="dataset"))&&!vFrozen)clearPreview();
      const layer=page==="dataset"?"frame":vId("layer").value;
      if(!vFrozen&&s.running&&["vision","camera","dataset"].includes(page)&&(layer==="frame"?s.bytes:s.result_seq)){
        const res=await fetch("/api/v1/vision/"+layer,{cache:"no-store"});
        if(!res.ok)throw Error("Chưa có ảnh");
        const blob=await res.blob(),bitmap=await createImageBitmap(blob);
        if(gen!==vGeneration||vFrozen){bitmap.close();return;}
        const seq=Number(res.headers.get("X-Frame-Id"));
        vBitmap?.close();vBitmap=bitmap;vPhoto=blob;vPhotoId="totet-"+Date.now()+"-"+seq;
        vLast=layer==="result"&&s.result_seq===seq?s.boxes:[];
        drawPreview();vId("save").disabled=false;vId("caption").textContent="MASTER · #"+seq+" · "+blob.size+" B";
      }
    }
  }catch{
    if(gen===vGeneration){vId("state").textContent="Không đọc được trạng thái hoặc ảnh từ MASTER";if(!vFrozen)clearPreview();}
  }
  if(gen===vGeneration)vTimer=setTimeout(()=>watchVision(gen),page==="bench"||page==="models"?1600:500);
}
function startVision(){
  const live=snapshot.status.mode==="firmware";
  for(const e of document.querySelectorAll("[data-studio]"))e.hidden=e.dataset.studio!==page;
  for(const e of document.querySelectorAll(".v-live"))e.disabled=!live;
  vId("monitor").hidden=["models","bench"].includes(page);
  vId("layer").disabled=page==="dataset";
  vId("note").textContent="";
  vId("state").textContent=live?"Đang đọc MASTER":"SIMULATION MODE · Không có camera thật";
  vDevice="";if(live)void watchVision(vGeneration);
}
function setupVision(){
  for(const [i,label] of vNames.entries())if(i)vId("model").add(new Option(label,i));
  vId("model").value="2";
  for(const [i,label] of vNames.entries())vId("bridge-model").add(new Option(label,i));
  for(const gesture of ["one","two","three","four","five","like","ok","call","dislike"])vId("gesture").add(new Option(gesture));
  for(const [name,size,shape,id,reason,reference] of vCatalog){
    const row=node("article"),state=id===3?"Có trong app":id?"Nạp PSRAM · chờ thử board":({BLOCKED_STORAGE:"Vượt ngân sách nhúng app",NO_ADAPTER:"Chưa có bộ xử lý",HOST_ONLY:"Chưa tích hợp TFLite Micro"}[reason]??reason);
    row.append(node("strong",name),node("span",size+" B · "+shape+" · "+state+(reference?" · Tham khảo S3 "+reference+" ms":"")),node("small","Đã kiểm file trên laptop · RAM thực tế chưa đo"));
    vId("list").append(row);
  }
  const bind=(key,fn)=>{vId(key).onclick=async()=>{
    try{vId(key).disabled=true;vId("note").textContent="";await fn();}
    catch(e){vId("note").textContent=visionErrorText(e.message);}
    finally{vId(key).disabled=false;}
  }};
  const bridgeCommand=async(command,fields={})=>renderBridge(await api("bridge/control",{command,...fields}));
  bind("bridge-start",async()=>{
    vId("layer").value="frame";
    await bridgeCommand("start");
  });
  bind("bridge-stop",async()=>{
    await bridgeCommand("stop");
    clearPreview();
  });
  bind("bridge-retry",()=>bridgeCommand("retry"));
  vId("bridge-model").onchange=async()=>{
    try{
      const model=vNum("bridge-model");
      await bridgeCommand("model",{model});
      if(!model && bridgeIntent?.wanted)await vCmd("ai_stop");
      vId("layer").value=model?"result":"frame";
    }catch(e){vId("note").textContent=visionErrorText(e.message);}
  };
  vId("source").onchange=()=>{
    const lan=vId("source").value==="lan";
    vId("lan-panel").hidden=!lan;
    vId("otg-panel").hidden=lan;
  };
  bind("lan-start",async()=>{
    await vCmd("lan_start",{ip:vId("lan-ip").value.trim(),key:vId("lan-key").value.trim(),fps:vNum("lan-fps")});
    vId("lan-key").value="";
  });
  bind("probe",()=>vCmd("probe",{vbus_checked:vId("check").checked}));
  bind("start",()=>{const [width,height,interval]=vId("mode").value.split(",").map(Number);return vCmd("start",{width,height,interval});});
  bind("stop",()=>vCmd("stop"));
  bind("ai",async()=>{await vCmd("ai",{type:vNum("model"),...vRoi(),score:vNum("score"),nms:vNum("nms"),art:vNum("art")});vId("layer").value="result";});
  bind("halt",async()=>{await vCmd("ai_stop");vId("layer").value="frame";clearPreview();});
  bind("arm",()=>vCmd("rule",{enable:true,gesture:vId("gesture").selectedIndex,action:vId("action").selectedIndex,dwell:vNum("dwell"),cooldown:vNum("cooldown")}));
  bind("disarm",()=>vCmd("rule",{enable:false}));
  bind("read",async()=>{const path=vId("diag").value;
    if(["system/status","vision/status","vision/usb","display/status"].includes(path))
      vId("report").textContent=JSON.stringify(await api(path),null,2);});
  bind("unload",()=>vCmd("unload"));
  bind("load",async()=>{
    const file=vId("file").files[0],entry=vCatalog.find(([name,size,,id])=>id>3&&file?.name===name+".espdl"&&size===file.size);
    if(!entry)throw Error("Cần đúng tệp .espdl có hỗ trợ PSRAM.");
    await vCmd("upload",{type:entry[3]});
    for(let pos=0;pos<file.size;pos+=8192){
      await api("vision/chunk",file.slice(pos,pos+8192),"application/octet-stream");
      vId("note").textContent=Math.min(100,Math.round((pos+8192)*100/file.size))+"%";
    }
    vId("note").textContent="MASTER đã xác minh SHA-256. Chọn model tại AI Vision.";
    vId("model").value=String(entry[3]);
  });
  function download(blob,ext){
    if(!vPhoto)return;
    const a=document.createElement("a");a.href=URL.createObjectURL(blob);a.download=vPhotoId+ext;a.click();
    setTimeout(()=>URL.revokeObjectURL(a.href),3000);
  }
  for(const k of ["save","image"])bind(k,()=>download(vPhoto,".jpg"));
  bind("freeze",()=>{
    if(!vPhoto)return;
    vFrozen=!vFrozen;vId("freeze").textContent=vFrozen?"Tiếp tục":"Giữ ảnh";
    vId("label").disabled=vId("image").disabled=!vFrozen;
  });
  bind("label",()=>{
    const {x,y,w,h}=vRoi();
    if(!vFrozen||!vId("class").checkValidity()||!vId("class").value||w<1||h<1||x+w>100||y+h>100)throw Error("Kiểm tra khung và lớp.");
    const line=[vNum("class"),(x+w/2)/100,(y+h/2)/100,w/100,h/100].join(" ")+"\n";
    download(new Blob([line],{type:"text/plain"}),".txt");
  });
  const setRoi=(...values)=>{["x","y","w","h"].forEach((k,i)=>vId(k).value=values[i]);drawPreview();};
  bind("all",()=>setRoi(0,0,100,100));
  for(const k of ["x","y","w","h"])vId(k).oninput=drawPreview;
  const c=vId("canvas");
  function point(e){const r=c.getBoundingClientRect();return [(e.clientX-r.left)/r.width,(e.clientY-r.top)/r.height].map(n=>Math.min(100,Math.max(0,Math.round(n*100))));}
  c.onpointerdown=e=>{vDrag=point(e);c.setPointerCapture(e.pointerId);};
  c.onpointermove=e=>{
    if(!vDrag)return;
    const [x,y]=point(e),[a,b]=vDrag;
    setRoi(Math.min(x,a),Math.min(y,b),Math.abs(x-a),Math.abs(y-b));
  };
  c.onpointerup=c.onpointercancel=()=>vDrag=null;
}

setupVision();
setup();
