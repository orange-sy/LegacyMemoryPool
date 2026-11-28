#include "protocol.h"
#include "engine.h"
#include "tank.h"

namespace {
unsigned u16(const uint8_t *p) { return p[0] | (unsigned(p[1]) << 8); }
uint32_t u32(const uint8_t *p) { return u16(p) | (uint32_t(u16(p + 2)) << 16); }
bool checkTech(const HqEngine &e, unsigned nodes, unsigned first, unsigned second) {
    constexpr unsigned count = sizeof(hq::costs) / sizeof(hq::costs[0]);
    if ((nodes & e.tech) != e.tech || nodes >> count || first > 4 || second > 4 ||
        (first && !(nodes & (1u << 4))) || (second && !(nodes & (1u << 5))) ||
        (first && first == second)) return false;
    unsigned cost = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (!(nodes & (1u << i))) continue;
        const unsigned parent = hq::requiresNode[i];
        if (parent && !(nodes & (1u << (parent - 1)))) return false;
        if (!hq::has(e, i)) {
            if (hq::requiredArchives[i] && hq::completeArchives(e)<hq::requiredArchives[i]) return false;
            cost += hq::costs[i];
        }
    }
    return cost <= e.samples;
}
}

uint8_t hq_crc8(const uint8_t *data, size_t bytes) {
    uint8_t crc = 0;
    for (size_t i = 0; i < bytes; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit) crc = (crc << 1) ^ (crc & 128 ? 7 : 0);
    }
    return crc;
}

int hq_command(HqEngine *e, const uint8_t *frame, size_t bytes) {
    if (!frame || bytes < 4 || bytes > 259 || frame[0] != 0xaa || size_t(frame[2]) + 4 != bytes ||
        hq_crc8(frame, bytes - 1) != frame[bytes - 1]) return 0;
    const unsigned size = frame[2];
    const auto *p = frame + 3;
    if(frame[1]>=hq::TankMark && frame[1]<=hq::TankBenthic)return hq::tankCommand(*e,frame[1],p,size);
    switch (frame[1]) {
        case 0x01: {
            if (size != 6) return 0;
            const auto epoch = u32(p);
            const int zone = static_cast<int16_t>(u16(p + 4));
            if (!epoch || zone < -720 || zone > 840) return 0;
            hq_set_clock(e, epoch, zone);
            return 1;
        }
        case 0x02: {
            if (size != 3 || u16(p) >= HQ_WIDTH || !p[2] || p[2] > 12) return 0;
            return hq_feed(e, u16(p), p[2]) > 0;
        }
        case 0x03:
            if (size != 1 || p[0] > 3) return 0;
            hq_region(e, p[0]);
            return e->region == p[0];
        case 0x04: {
            if (size != 6) return 0;
            const uint32_t nodes = u32(p);
            if (!checkTech(*e, nodes, p[4], p[5])) return 0;
            e->beacons[0] = p[4]; e->beacons[1] = p[5];
            for (unsigned i = 0; i < sizeof(hq::costs) / sizeof(hq::costs[0]); ++i)
                if ((nodes & (1u << i)) && !hq::has(*e, i)) hq_upgrade(e, i);
            e->dirty = e->urgent = true;
            return 1;
        }
        case 0x05: {
            if ((size != 8 && size != 9) || (size == 9 && p[8] > HQ_SENSOR_MASK) || u16(p) >= 1440 || u16(p + 2) >= 1440 ||
                p[4] > 1 || p[5] > 1 || p[6] > 2 || p[7] > (hq::has(*e,2)?3:hq::has(*e,1)?2:1)) return 0;
            HqSettings settings{static_cast<uint16_t>(u16(p)), static_cast<uint16_t>(u16(p + 2)),
                                p[4], p[5], p[6], p[7]};
            hq_set_settings(e, &settings);
            if (size == 9) hq_set_sensor_disabled(e,p[8]);
            return 1;
        }
        case 0x07:
            if (!size) return hq_invite(e);
            return size==4 && u32(p) && hq_invite_request(e,u32(p));
        case 0x06: return size == 0 && hq_calibrate(e);
        case 0x08: return size == 2 && (!e->tank.enabled || p[1]==HQ_SHOP_BUY) && hq_shop(e, p[0], p[1]);
        case 0x09: return size==5 && !e->tank.enabled && hq_pointer(e,p[0],u32(p+1));
        case 0x0a: return size==3 && (!e->tank.enabled || p[0]!=HQ_MARKET_PASS) && hq_trade(e,p[0],p[1],p[2]);
        case 0x0b: return size==4 && hq_configure_layout(e,p[0],p[1],p[2],p[3]);
        case 0x0c: return size==4 && (!e->tank.enabled || (p[0]==0 && p[1]==1)) && hq_equip_in_zone(e,p[0],p[1],p[2],p[3]);
        case 0x12: // 0 rest, 1 wake, 2 listen, 3 reply, 4 end
            if (size!=1 || p[0]>4) return 0;
            e->shellState=p[0]; e->shell=p[0]>0 && p[0]<4;
            e->speech[0]=0; e->speechTime=e->lastTouch=e->now;
            return 1;
        case 0x11: return hq_shell(e, reinterpret_cast<const char *>(p), size);
        default: return 0;
    }
}
