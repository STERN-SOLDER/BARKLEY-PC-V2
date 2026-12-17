#include "messenger.h"
#include "messenger_wire.h"
#include "hardware.h"
#include "keypad.h"
#include <WiFi.h>
#include <Preferences.h>
#include <atomic>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
#include <freertos/queue.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#if CONFIG_IDF_TARGET_ESP32S3
#include "network_service.h"
#include "s3_board.h"
#endif

namespace Messenger {
namespace {
using namespace MessengerWire;
constexpr uint8_t CHANNEL = 6;
constexpr size_t CODE_LENGTH = 16;
constexpr uint8_t BROADCAST[6] = {255, 255, 255, 255, 255, 255};
constexpr uint8_t HISTORY = 12;
constexpr uint8_t RX_COUNT = 6;
constexpr uint8_t MAX_ATTEMPTS = 6;
enum class View : uint8_t { Pair, Code, Waiting, Chat, Smiles };
enum class Delivery : uint8_t { Ready, Sending, Failed };

struct Peer {
    uint8_t address[6];
    uint8_t key[16];
};

struct RxPacket {
    uint8_t address[6];
    uint8_t length;
    uint8_t data[MAX_PACKET];
};

struct Message {
    uint8_t length;
    bool outgoing;
    uint8_t text[TEXT_MAX];
};

StaticQueue_t rxState;
alignas(4) uint8_t rxStorage[RX_COUNT * sizeof(RxPacket)];
QueueHandle_t rxQueue = nullptr;
std::atomic<bool> txBusy{false};
uint32_t lastTx = 0, session = 0, sequence = 0;
uint32_t establishedAt = 0, lastReply = 0, lastPing = 0, lastInvite = 0;
uint32_t candidateAt = 0, lastCandidatePing = 0, pairingAt = 0;
bool hasReply = false;
bool radioReady = false, espNowStarted = false, authReady = false;
bool paired = false, candidateReady = false, pairing = false;
bool active = false;
Peer peer{}, candidate{};
uint8_t localAddress[6]{}, inviteTag[INVITE]{};
char code[CODE_LENGTH + 1]{};
uint8_t codeSize = 0;
mbedtls_md_context_t auth;
Frame ack{};
bool pong = false;

Message messages[HISTORY];
uint8_t messageHead = 0, messageCount = 0;
uint8_t draft[TEXT_MAX]{}, draftSize = 0, scroll = 0, smileIndex = 0;
uint8_t attempts = 0;
uint32_t lastAttempt = 0, draftNumber = 0;
Delivery delivery = Delivery::Ready;
Seen seen;

View view = View::Pair;
uint16_t light, dim;
bool dirty = true, fullPaint = true, historyDirty = true, lastOnline = false;
const char* notice = "";
uint32_t lastDraw = 0;
bool quit = false;

bool sameAddress(const uint8_t* a, const uint8_t* b) {
    return memcmp(a, b, 6) == 0;
}

bool validAddress(const uint8_t* address) {
    if ((address[0] & 1) || sameAddress(address, localAddress)) return false;
    uint8_t bits = 0;
    for (unsigned i = 0; i < 6; ++i) bits |= address[i];
    return bits != 0;
}

bool addPeer(const uint8_t* address, const uint8_t* key = nullptr) {
    esp_now_peer_info_t entry{};
    memcpy(entry.peer_addr, address, 6);
    entry.channel = CHANNEL;
    entry.ifidx = WIFI_IF_STA;
    entry.encrypt = key != nullptr;
    if (key) memcpy(entry.lmk, key, sizeof(entry.lmk));
    return esp_now_add_peer(&entry) == ESP_OK;
}

bool loadPeer(Peer& saved) {
    Preferences prefs;
    if (!prefs.begin("bpc-chat", true)) return false;
    const bool ok = prefs.getBytesLength("peer-v1") == sizeof(saved) &&
                    prefs.getBytes("peer-v1", &saved, sizeof(saved)) == sizeof(saved);
    prefs.end();
    return ok && validAddress(saved.address);
}

bool savePeer(const Peer& saved) {
    Preferences prefs;
    if (!prefs.begin("bpc-chat", false)) return false;
    const bool ok = prefs.putBytes("peer-v1", &saved, sizeof(saved)) == sizeof(saved);
    prefs.end();
    return ok;
}

void derive(const char* purpose, const uint8_t* address, uint8_t* output) {
    uint8_t input[12 + CODE_LENGTH + 12]{};
    memcpy(input, purpose, strlen(purpose));
    memcpy(input + 12, code, CODE_LENGTH);
    if (address) {
        const bool localFirst = memcmp(localAddress, address, 6) < 0;
        memcpy(input + 12 + CODE_LENGTH, localFirst ? localAddress : address, 6);
        memcpy(input + 18 + CODE_LENGTH, localFirst ? address : localAddress, 6);
    }
    mbedtls_sha256_ret(input, sizeof(input), output, 0);
}

bool authenticate(const uint8_t* key, const uint8_t* from, const uint8_t* to,
                  const uint8_t* data, size_t size, uint8_t* digest) {
    return mbedtls_md_hmac_starts(&auth, key, 16) == 0 &&
           mbedtls_md_hmac_update(&auth, from, 6) == 0 &&
           mbedtls_md_hmac_update(&auth, to, 6) == 0 &&
           mbedtls_md_hmac_update(&auth, data, size) == 0 &&
           mbedtls_md_hmac_finish(&auth, digest) == 0;
}

bool tagsEqual(const uint8_t* a, const uint8_t* b, size_t size) {
    uint8_t difference = 0;
    for (size_t i = 0; i < size; ++i) difference |= a[i] ^ b[i];
    return difference == 0;
}

                                                                            
void received(const uint8_t* address, const uint8_t* bytes, int length) {
    if (length < int(HEADER) || length > int(MAX_PACKET)) return;
    RxPacket packet{};
    memcpy(packet.address, address, 6);
    packet.length = uint8_t(length);
    memcpy(packet.data, bytes, length);
    xQueueSend(rxQueue, &packet, 0);
}

void sent(const uint8_t*, esp_now_send_status_t) {
    txBusy.store(false, std::memory_order_release);
}

bool startRadio() {
    rxQueue = xQueueCreateStatic(RX_COUNT, sizeof(RxPacket), rxStorage, &rxState);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    if (!WiFi.mode(WIFI_STA)) return false;
    WiFi.disconnect(false, false);
    if (esp_wifi_set_ps(WIFI_PS_NONE) != ESP_OK ||
        esp_wifi_set_channel(CHANNEL, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
        esp_wifi_get_mac(WIFI_IF_STA, localAddress) != ESP_OK || esp_now_init() != ESP_OK)
        return false;
    espNowStarted = true;
    mbedtls_md_init(&auth);
    authReady = true;
    if (mbedtls_md_setup(&auth, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1) != 0 ||
        esp_now_register_recv_cb(received) != ESP_OK || esp_now_register_send_cb(sent) != ESP_OK ||
        !addPeer(BROADCAST)) return false;
    session = esp_random();
    if (!session) session = 1;
    return true;
}

bool transmit(const Frame& frame, const Peer* target) {
    uint8_t bytes[MAX_PACKET];
    size_t size = encode(frame, bytes);
    if (!size) return false;
    const uint8_t* address = target ? target->address : BROADCAST;
    if (target) {
        uint8_t digest[32];
        if (!authenticate(target->key, localAddress, address, bytes, size, digest)) return false;
        memcpy(bytes + size, digest, TAG);
        size += TAG;
    }
    txBusy.store(true, std::memory_order_release);
    lastTx = millis();
    if (esp_now_send(address, bytes, size) != ESP_OK) txBusy.store(false, std::memory_order_release);
    return true;
}

void changeView(View next) {
    view = next;
    dirty = fullPaint = historyDirty = true;
}

void append(const uint8_t* text, uint8_t length, bool outgoing) {
    auto& line = messages[messageHead];
    memcpy(line.text, text, length);
    line.length = length;
    line.outgoing = outgoing;
    messageHead = (messageHead + 1) % HISTORY;
    if (messageCount < HISTORY) ++messageCount;
    if (outgoing) scroll = 0;
    else if (scroll && scroll < messageCount - 1) ++scroll;
    dirty = historyDirty = true;
}

void restorePeer() {
    paired = loadPeer(peer) && addPeer(peer.address, peer.key);
    hasReply = false;
    establishedAt = millis();
    lastPing = establishedAt - 2200;
}

void cancelPairing() {
    if (candidateReady) esp_now_del_peer(candidate.address);
    if (pairing) restorePeer();
    candidateReady = pairing = false;
    memset(code, 0, sizeof(code));
    codeSize = 0;
    changeView(paired ? View::Chat : View::Pair);
}

void startPairing(bool generate) {
    if (!radioReady) return;
    if (generate) {
        for (unsigned i = 0; i < CODE_LENGTH; ++i)
            code[i] = char('0' + esp_random() % 10);
        codeSize = CODE_LENGTH;
    }
    if (codeSize != CODE_LENGTH) return;
    uint8_t digest[32];
    derive("chat-invite", nullptr, digest);
    memcpy(inviteTag, digest, INVITE);
    if (paired) esp_now_del_peer(peer.address);
    paired = false;
    pairing = true;
    candidateReady = false;
    hasReply = false;
    ack = {};
    pong = false;
    pairingAt = millis();
    lastInvite = pairingAt - 350;
    notice = "";
    changeView(View::Waiting);
}

void receiveInvite(const RxPacket& packet, const Frame& frame, uint32_t now) {
    if (!pairing || candidateReady || !validAddress(packet.address) ||
        !tagsEqual(frame.data, inviteTag, INVITE)) return;
    memcpy(candidate.address, packet.address, 6);
    uint8_t key[32];
    derive("chat-link", candidate.address, key);
    memcpy(candidate.key, key, sizeof(candidate.key));
    candidateReady = addPeer(candidate.address, candidate.key);
    candidateAt = now;
    lastCandidatePing = now - 250;
}

void receiveFrame(const RxPacket& packet, uint32_t now) {
    Frame frame{};
    if (!decode(packet.data, packet.length, frame)) return;
    if (frame.kind == Kind::Invite) {
        receiveInvite(packet, frame, now);
        return;
    }
    const Peer* source = nullptr;
    if (paired && sameAddress(packet.address, peer.address)) source = &peer;
    else if (candidateReady && sameAddress(packet.address, candidate.address)) source = &candidate;
    if (!source) return;
    uint8_t digest[32];
    const size_t body = bodySize(frame);
    if (!authenticate(source->key, source->address, localAddress, packet.data, body, digest) ||
        !tagsEqual(digest, packet.data + body, TAG)) return;

    if (!paired) {
        if (frame.kind != Kind::Ping && frame.kind != Kind::Pong) return;
        peer = candidate;
        paired = true;
        candidateReady = pairing = false;
        establishedAt = now;
        lastPing = now - 2200;
        const bool saved = savePeer(peer);
        memset(code, 0, sizeof(code));
        codeSize = 0;
        messageCount = messageHead = scroll = draftSize = 0;
        draftNumber = 0;
        delivery = Delivery::Ready;
        seen = {};
        notice = saved ? "Paired" : "Paired until power off (save failed)";
        changeView(View::Chat);
    }
    lastReply = now;
    hasReply = true;
    if (frame.kind == Kind::Ping) pong = true;
    if (frame.kind == Kind::Text) {
        if (seen.add(frame.session, frame.number)) append(frame.data, frame.length, false);
        ack = {Kind::Ack, frame.session, frame.number, 0, nullptr};
    }
    if (frame.kind == Kind::Ack && delivery != Delivery::Ready &&
        frame.session == session && frame.number == draftNumber) {
        append(draft, draftSize, true);
        draftSize = 0;
        draftNumber = 0;
        delivery = Delivery::Ready;
        notice = "Delivered";
    }
}

bool online(uint32_t now) {
    return paired && hasReply && uint32_t(now - lastReply) < 7000;
}

void radioPoll(uint32_t now) {
    RxPacket packet;
    for (unsigned i = 0; i < RX_COUNT && xQueueReceive(rxQueue, &packet, 0); ++i)
        receiveFrame(packet, now);
    if (pairing && uint32_t(now - pairingAt) >= 60000) {
        cancelPairing();
        notice = "No match. Check the code and try again.";
    }
    if (candidateReady && uint32_t(now - candidateAt) >= 4000) {
        esp_now_del_peer(candidate.address);
        candidateReady = false;
    }
    if (delivery == Delivery::Sending && attempts >= MAX_ATTEMPTS &&
        uint32_t(now - lastAttempt) >= 400) {
        delivery = Delivery::Failed;
        notice = "No reply. Enter retries.";
        dirty = true;
    }
    const uint32_t txGap = now - lastTx;
    if (txGap < 22 || (txBusy.load(std::memory_order_acquire) && txGap < 200)) return;
    if (paired) {
        if (ack.number) {
            transmit(ack, &peer);
            ack = {};
        } else if (pong) {
            transmit({Kind::Pong, session, 0, 0, nullptr}, &peer);
            pong = false;
        } else if (delivery == Delivery::Sending && attempts < MAX_ATTEMPTS &&
                   (!attempts || uint32_t(now - lastAttempt) >= 400)) {
            transmit({Kind::Text, session, draftNumber, draftSize, draft}, &peer);
            ++attempts;
            lastAttempt = now;
        } else if (uint32_t(now - lastPing) >= (uint32_t(now - establishedAt) < 6000 ? 350u : 2200u)) {
            transmit({Kind::Ping, session, 0, 0, nullptr}, &peer);
            lastPing = now;
        }
    } else if (pairing) {
        if (uint32_t(now - lastInvite) >= 350) {
            transmit({Kind::Invite, session, 0, INVITE, inviteTag}, nullptr);
            lastInvite = now;
        } else if (candidateReady && uint32_t(now - lastCandidatePing) >= 240) {
            transmit({Kind::Ping, session, 0, 0, nullptr}, &candidate);
            lastCandidatePing = now;
        }
    }
}

void editDraft() {
    draftNumber = 0;
    delivery = Delivery::Ready;
    notice = "";
    dirty = true;
}

void sendDraft() {
    if (!draftSize || !paired || delivery == Delivery::Sending) return;
    if (!draftNumber) {
        if (!++sequence) ++sequence;
        draftNumber = sequence;
    }
    attempts = 0;
    delivery = Delivery::Sending;
    notice = "Sending...";
    dirty = true;
}

constexpr uint16_t PANEL = 0x10A3;
constexpr uint16_t SELF = 0x1987;
constexpr uint8_t COLUMNS = 34;

void label(int x, int y, const char* text, uint16_t color, uint8_t size = 1) {
    tft.setTextSize(size);
    tft.setTextColor(color);
    tft.setCursor(x, y);
    tft.print(text);
}

void smile(int x, int y, uint8_t index, uint16_t color) {
    tft.drawCircle(x + 4, y + 5, 4, color);
    tft.drawPixel(x + 2, y + 4, color);
    tft.drawPixel(x + 6, y + 4, color);
    switch (index) {
        case 0: tft.drawLine(x + 2, y + 6, x + 4, y + 8, color);
                tft.drawLine(x + 4, y + 8, x + 6, y + 6, color); break;
        case 1: tft.drawFastHLine(x + 2, y + 7, 5, color); break;
        case 2: tft.drawLine(x + 2, y + 8, x + 4, y + 6, color);
                tft.drawLine(x + 4, y + 6, x + 6, y + 8, color); break;
        case 3: tft.drawCircle(x + 4, y + 7, 1, color); break;
        case 4: tft.drawFastHLine(x + 5, y + 4, 3, color);
                tft.drawFastHLine(x + 3, y + 7, 3, color); break;
        case 5: tft.drawFastHLine(x + 1, y + 5, 7, color);
                tft.drawPixel(x + 4, y + 7, color); break;
        case 6: tft.drawPixel(x + 2, y + 6, TFT_CYAN);
                tft.drawFastHLine(x + 3, y + 7, 3, color); break;
        case 7: tft.drawFastHLine(x + 2, y + 6, 5, color);
                tft.drawPixel(x + 3, y + 7, color);
                tft.drawPixel(x + 5, y + 7, color); break;
    }
}

void atoms(int x, int y, const uint8_t* text, uint8_t size, uint16_t color, bool wrap) {
    for (uint8_t i = 0; i < size; ++i) {
        const int px = x + 8 * (wrap ? i % COLUMNS : i);
        const int py = y + (wrap ? 12 * (i / COLUMNS) : 0);
        if (text[i] >= FIRST_SMILE) smile(px, py, text[i] - FIRST_SMILE, color);
        else tft.drawChar(px + 1, py + 1, text[i], color, color, 1);
    }
}

void drawHistory() {
    tft.fillRect(0, 48, 320, 120, TFT_BLACK);
    if (!messageCount) {
        label(17, 85, "No messages yet", dim);
        label(17, 101, "Open Messenger on the other Barkley.", dim);
    }
    int bottom = 166;
    for (int i = scroll; i < messageCount; ++i) {
        const auto& line = messages[(messageHead + HISTORY - 1 - i) % HISTORY];
        const int height = 16 + 12 * ((line.length + COLUMNS - 1) / COLUMNS);
        const int top = bottom - height;
        if (top < 48) break;
        const int x = line.outgoing ? 26 : 8;
        tft.fillRoundRect(x, top, 286, height, 5, line.outgoing ? SELF : PANEL);
        label(x + 7, top + 5, line.outgoing ? "YOU / DELIVERED" : "BARKLEY", light);
        atoms(x + 7, top + 15, line.text, line.length, TFT_WHITE, true);
        bottom = top - 4;
    }
    historyDirty = false;
}

void drawChat() {
    if (historyDirty || fullPaint) drawHistory();
    tft.fillRect(0, 168, 320, 56, TFT_BLACK);
    label(9, 175, notice, light);
    tft.drawRoundRect(8, 188, 304, 17, 4, delivery == Delivery::Sending ? dim : light);
    const uint8_t show = draftSize < 36 ? draftSize : 36;
    atoms(13, 191, draft + draftSize - show, show, TFT_WHITE, false);
    if (!draftSize) label(13, 193, "Type a message", dim);
#if CONFIG_IDF_TARGET_ESP32S3
    label(9, 213, "Enter send  Ctrl+Space smiles  Dial history", dim);
#else
    label(9, 213, "Enter send  Tab smiles  Ctrl+S/X history", dim);
#endif
    const char* mode =
#if CONFIG_IDF_TARGET_ESP32S3
        Keypad.inputModeName();
#else
        Keypad.isFnPressed() ? "123" : "ABC";
#endif
    tft.fillRect(246, 29, 73, 14, TFT_BLACK);
    label(250, 32, mode, dim);
}

void draw(uint32_t now) {
    if (fullPaint) {
        tft.fillRect(0, 23, 320, 201, TFT_BLACK);
        tft.setTextFont(1);
        tft.setTextWrap(false);
    }
    tft.fillRect(0, 25, 320, 22, TFT_BLACK);
    label(8, 28, "Messenger", light, 2);
    label(157, 32, online(now) ? "Peer online" : paired ? "Peer away" : "ESP-NOW", dim);
    tft.drawFastHLine(8, 45, 304, dim);
    if (view == View::Chat) {
        drawChat();
    } else if (view == View::Smiles) {
        tft.fillRect(0, 48, 320, 176, TFT_BLACK);
        static const char* names[] = {"Happy", "Neutral", "Sad", "Surprise", "Wink", "Cool", "Tear", "Grin"};
        for (int i = 0; i < SMILES; ++i) {
            const int x = 9 + (i % 4) * 77, y = 71 + (i / 4) * 44;
            if (i == smileIndex) tft.drawRoundRect(x, y, 71, 35, 4, light);
            smile(x + 30, y + 4, i, light);
            label(x + 9, y + 20, names[i], TFT_WHITE);
        }
        label(9, 180, "S/X or dial select  Enter insert  Esc back", dim);
    } else {
        tft.fillRect(0, 48, 320, 176, TFT_BLACK);
        if (view == View::Pair) {
            label(10, 69, "Connect two Barkleys", light, 2);
            label(10, 110, "Enter  Generate a code", TFT_WHITE);
            label(10, 132, "Space  Enter the other device's code", TFT_WHITE);
        } else if (view == View::Code) {
            label(10, 69, "Enter the 16-digit code", light, 2);
            label(10, 135, "Use Fn for digits. Enter starts pairing.", dim);
        } else {
            label(10, 69, "Pairing", light, 2);
            label(10, 135, "Type this code on the other device.", dim);
            label(10, 151, "Both must remain on this screen.", dim);
        }
        if (view == View::Code || view == View::Waiting) {
            char grouped[20];
            unsigned at = 0;
            for (unsigned i = 0; i < CODE_LENGTH; ++i) {
                if (i && i % 4 == 0) grouped[at++] = ' ';
                grouped[at++] = i < codeSize ? code[i] : '_';
            }
            grouped[at] = 0;
            label(10, 106, grouped, TFT_WHITE, 2);
        }
        label(10, 180, radioReady ? notice : "Radio unavailable. Esc opens the main menu.", light);
        label(10, 213, "Esc back  /  S3 Ctrl+Q", dim);
    }
    dirty = fullPaint = false;
}

void moveHistory(int delta) {
    const int index = int(scroll) + delta;
    if (index < 0 || index >= messageCount) return;
    scroll = uint8_t(index);
    dirty = historyDirty = true;
}

void input(KeyCode key, char ch, bool ctrl, int direction, bool back, bool pairKey, bool smilesKey) {
    if (back) {
        if (view == View::Smiles) changeView(View::Chat);
        else if (view == View::Waiting) cancelPairing();
        else if (view == View::Code) changeView(View::Pair);
        else if (view == View::Pair && paired) changeView(View::Chat);
        else quit = true;
        return;
    }

    if (view == View::Pair) {
        if (key == KEY_ENTER) startPairing(true);
        if (key == KEY_SPACE && radioReady) {
            memset(code, 0, sizeof(code));
            codeSize = 0;
            notice = "";
            changeView(View::Code);
        }
        return;
    }
    if (view == View::Code) {
        if (ch >= '0' && ch <= '9' && codeSize < CODE_LENGTH) code[codeSize++] = ch;
        if (key == KEY_BACK && codeSize) code[--codeSize] = 0;
        if (key == KEY_ENTER) {
            if (codeSize == CODE_LENGTH) startPairing(false);
            else notice = "Enter all 16 digits.";
        }
        dirty = true;
        return;
    }
    if (view == View::Waiting) return;
    if (view == View::Smiles) {
        if (direction) smileIndex = (smileIndex + direction + SMILES) % SMILES;
        if (key == KEY_ENTER) {
            if (draftSize < TEXT_MAX) {
                draft[draftSize++] = FIRST_SMILE + smileIndex;
                editDraft();
            }
            changeView(View::Chat);
        }
        dirty = true;
        return;
    }

    if (direction) moveHistory(direction);
    if (delivery == Delivery::Sending) return;
    if (pairKey) {
        if (radioReady) changeView(View::Pair);
    } else if (smilesKey) {
        changeView(View::Smiles);
    } else if (key == KEY_ENTER) {
        sendDraft();
    } else if (key == KEY_BACK && draftSize) {
        --draftSize;
        editDraft();
    } else if (!ctrl && ch >= 32 && ch <= 126 && draftSize < TEXT_MAX) {
        draft[draftSize++] = uint8_t(ch);
        editDraft();
    }
}

void readKeys() {
    for (unsigned i = 0; i < 12 && !quit; ++i) {
#if CONFIG_IDF_TARGET_ESP32S3
        S3Board::pollEncoder();
        if (Keypad.available(false) <= 0) break;
        const bool text = view == View::Chat || view == View::Code;
        Keypad.setInputContext(text ? BPCInput::Context::Text : BPCInput::Context::Default);
        BPCInput::Event event;
        if (!Keypad.readInput(event)) continue;
        if (event.kind == BPCInput::Kind::ModeChanged) dirty = true;
        if (!event.pressed()) continue;
        const bool ctrl = event.modifiers & BPCInput::Ctrl;
        int direction = event.source == BPCInput::Source::Encoder ? event.delta : 0;
        if ((view == View::Smiles || ctrl) && event.source == BPCInput::Source::Matrix) {
            if (event.sw == 5) direction = -1;
            if (event.sw == 6) direction = 1;
        }
        const bool back = event.key == KEY_ESC || (ctrl && event.sw == 0);
        const bool erase = ctrl && event.sw == 2;
        input(erase ? KEY_BACK : event.key, event.text, ctrl, direction, back,
              ctrl && event.sw == 18, ctrl && event.sw == 15);
#else
        if (Keypad.available() <= 0) break;
        const KeyCode key = Keypad.getKey();
        if (key == KEY_NONE) continue;
        const bool ctrl = Keypad.isCtrlPressed();
        int direction = 0;
        if (ctrl || view == View::Smiles) {
            if (key == KEY_S) direction = -1;
            if (key == KEY_X) direction = 1;
        }
        if (key == KEY_FN) dirty = true;
        input(key, Keypad.getChar(), ctrl, direction, key == KEY_ESC || key == KEY_MENU,
              ctrl && key == KEY_B, key == KEY_TAB || (ctrl && key == KEY_SPACE));
#endif
    }
}

#if CONFIG_IDF_TARGET_ESP32S3
bool displayReady() { return displaysReady(); }
#else
bool displayReady() { return true; }
#endif
}             

void begin(uint16_t accent, uint16_t muted) {
    if (active) return;
    active = true;
    light = accent;
    dim = muted;
    quit = lastOnline = false;
    delivery = Delivery::Ready;
    draftNumber = sequence = 0;
    ack = {};
    pong = false;
    lastTx = millis() - 200;
    txBusy.store(false);
#if CONFIG_IDF_TARGET_ESP32S3
    NetworkService::setDirectRadio(true);
#endif
    radioReady = startRadio();
    if (radioReady) restorePeer();
    notice = paired ? "Ctrl+B pairs again." : "";
    changeView(paired ? View::Chat : View::Pair);
}

bool poll() {
    if (!active) return false;
    const uint32_t now = millis();
    if (radioReady) radioPoll(now);
    if (!displayReady()) {
        dirty = fullPaint = true;
        return true;
    }
    readKeys();
    if (quit) return false;
    const bool ready = online(now);
    if (ready != lastOnline) {
        lastOnline = ready;
        dirty = true;
    }
    if (dirty && (fullPaint || uint32_t(now - lastDraw) >= 45)) {
        draw(now);
        lastDraw = now;
    }
    return true;
}

void close() {
    if (!active) return;
    if (espNowStarted) {
        esp_now_unregister_recv_cb();
        esp_now_unregister_send_cb();
        esp_now_deinit();
    }
    if (authReady) mbedtls_md_free(&auth);
    espNowStarted = authReady = radioReady = paired = pairing = candidateReady = false;
    memset(code, 0, sizeof(code));
    codeSize = 0;
    WiFi.mode(WIFI_OFF);
#if CONFIG_IDF_TARGET_ESP32S3
    Keypad.setInputContext(BPCInput::Context::Default);
    NetworkService::setDirectRadio(false);
#endif
    active = false;
}
}                       
