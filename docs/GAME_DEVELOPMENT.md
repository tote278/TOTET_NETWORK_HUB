# Game Center 32×8

Trong alpha.2, giữ **A** để vào menu. Gạt trái/phải hoặc nhấn **4/6** để chọn Trail, Loop, Paddle, Bricks, Runner, Orbit, Road, Glide hoặc Stack. Chọn mức bằng **2/8**, khởi động bằng **5** hoặc **A**. Trong game, **A** thực hiện thao tác riêng của trò, **5** pause/resume, **0** chơi lại, **C** về menu, **#** về preset LED. Điểm cao alpha.2 lưu ở NVS khi về trạng thái kết thúc hoặc thoát.

Alpha.1 có hai game theo cơ chế rắn. **Trail** kết thúc khi chạm vách hoặc thân. **Loop** nối các cạnh và vẫn thua khi chạm thân. Ăn điểm sáng để tăng chiều dài và điểm, lấp đầy lưới để thắng. Hiển thị điểm và kỷ lục sau lượt chơi.

Giữ **A** để mở menu SLAVE. Chọn độ khó **1–3**, dùng **A** cho Trail hoặc **B** cho Loop. **2 / 4 / 6 / 8** điều hướng, **5** tạm dừng, **0** chơi lại, **C** về menu, **#** thoát và trở về preset đang dùng. Trong game có thể dùng trục joystick đã xác minh để điều hướng, nút joystick được xác nhận có thể tạm dừng. Trang **Game Center** trên MASTER alpha.1 có điều khiển phiên và preview framebuffer thật qua UART. Có thể chơi chỉ bằng keypad khi MASTER offline.

## Thêm game

Đặt logic giới hạn bộ nhớ vào module cạnh [game_engine.cpp](../slave/src/game_engine.cpp). `GameEngine::step()` là mẫu tick logic, `GameEngine::render()` là mẫu render. `action()` trong [main.cpp](../slave/src/main.cpp) ưu tiên input game khi đang chơi. Renderer nhận `ScreenFrame` logical và giữ SPI trên driver display. Giữ phần logic độc lập ESP32 để test trong [game_engine_test.cpp](../tests/game_engine_test.cpp). Lưu high score khi kết thúc/thoát lượt có kỷ lục mới. Key `game-hi` tách khỏi cấu hình display.

Pong, Breakout, Dino, Invaders, Flappy và nhóm B còn mở. Sau khi xác thực keypad, joystick và UART trên hai board, bổ sung game với test điều kiện thắng/thua, input, tốc độ và khôi phục preset trước khi đưa vào menu.
