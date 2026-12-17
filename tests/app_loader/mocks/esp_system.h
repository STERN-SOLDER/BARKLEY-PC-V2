#pragma once
struct Restarted{};inline void esp_restart(){throw Restarted();}
