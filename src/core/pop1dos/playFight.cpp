// The sword fights, as PRINCE.EXE plays them: drawing and sheathing the
// sword, striking, parrying, stepping with the sword, and who is hurt.

#include "core/pop1dos/play.h"

namespace pop1dos {

namespace {
constexpr uint16_t kRefracTimer = 0x0FBC;   // 12 words: frames a guard waits after he is hurt, by skill
} // namespace

// draw_sword (1000:6e95)
void Play::draw_sword()
{
    int seq = 0x37;
    release_arrows();
    controlShift2_ = 1;
    controlForward_ = 1;
    if (char_.charid == 0) {
        play_sound(0x13);
        offguard_ = 0;
    } else if (char_.charid != 1) {
        seq = 0x5A;
    }
    char_.sword = 2;
    seqtbl_offset_char(seq);
}

// control_with_sword (1000:6edf)
void Play::control_with_sword()
{
    if (char_.action >= 2)
        return;
    if (get_tile_at_char() == kLoose || canGuardSeeKid_ >= 2) {
        const uint16_t distance = uint16_t(char_opp_dist());
        if (distance < 90) {
            swordfight();
            return;
        }
        if (int16_t(distance) < 0) {
            if (distance > uint16_t(-4)) {
                swordfight();
            } else {
                seqtbl_offset_char(0x3C);   // he turns with the sword (they changed sides)
            }
            return;
        }
    }
    if (char_.charid == 0 && char_.alive < 0)
        holdingSword_ = 0;
    if (char_.charid < 2) {
        if (char_.frame == 0xAB) {
            // Nobody to fight: he puts the sword away
            char_.sword = 0;
            seqtbl_offset_char(0x5C);
        }
        return;
    }
    swordfight();
}

// swordfight (1000:6f53)
void Play::swordfight()
{
    const int frame = char_.frame;
    const int charid = char_.charid;
    int seq;
    if (frame == 0xA1 && controlShift2_ >= 0) {
        seq = 0x39;     // after a parry he steps back
    } else {
        if (controlShift2_ < 0) {
            if (charid == 0)
                kidSwordStrike_ = 15;
            sword_strike();
            if (controlShift2_ == 1)
                return;
        }
        if (controlDown_ >= 0) {
            if (controlUp_ < 0)
                parry();
            else if (controlForward_ < 0)
                forward_with_sword();
            else if (controlBackward_ < 0)
                back_with_sword();
            return;
        }
        if (frame != 0x9E && frame != 0xAA && frame != 0xAB)
            return;
        // Down: he puts the sword away
        controlDown_ = 1;
        char_.sword = 0;
        if (charid == 0) {
            offguard_ = 1;
            guardRefrac_ = 9;
            holdingSword_ = 0;
            seq = 0x5D;
        } else if (charid == 1) {
            seq = 0x5C;
        } else {
            seq = 0x57;
        }
    }
    seqtbl_offset_char(seq);
}

// sword_strike (1000:7028)
void Play::sword_strike()
{
    const int frame = char_.frame;
    int seq;
    if (frame == 0x9D || frame == 0x9E || frame == 0xAA || frame == 0xAB || frame == 0xA5)
        seq = char_.charid == 0 ? 0x4B : 0x3A;
    else if (frame == 0x96 || frame == 0xA1)
        seq = 0x42;     // a strike straight after a parry
    else
        return;
    controlShift2_ = 1;
    seqtbl_offset_char(seq);
}

// parry (1000:7087)
void Play::parry()
{
    const int frame = char_.frame;
    const int oppFrame = opp_.frame;
    const int charid = char_.charid;
    int seq = 0x3E;
    bool playNow = false;
    if (frame == 0x9E || frame == 0xAA || frame == 0xAB || frame == 0xA8 || frame == 0xA5) {
        if (char_opp_dist() > 31 && charid != 0) {
            back_with_sword();
            return;
        }
        if (charid == 0) {
            if (oppFrame == 0xA8)
                return;
            // The prince parries the third frame of a strike at once
            if (oppFrame != 0x97 && oppFrame != 0x98 && oppFrame != 0xA2 && oppFrame == 0x99)
                playNow = true;
        } else if (oppFrame != 0x98) {
            return;
        }
    } else {
        if (frame != 0xA7)
            return;
        seq = 0x3D;
    }
    controlUp_ = 1;
    seqtbl_offset_char(seq);
    if (playNow)
        play_seq();
}

// back_with_sword (1000:6e2d)
void Play::back_with_sword()
{
    const int frame = char_.frame;
    if (frame == 0x9E || frame == 0xAA || frame == 0xAB) {
        controlBackward_ = 1;
        seqtbl_offset_char(0x39);
    }
}

// forward_with_sword (1000:6e5b)
void Play::forward_with_sword()
{
    const int frame = char_.frame;
    if (frame == 0x9E || frame == 0xAA || frame == 0xAB) {
        controlForward_ = 1;
        seqtbl_offset_char(char_.charid == 0 ? 0x56 : 0x38);
    }
}

// check_sword_hurting (1000:481a): each one's strike against the other
void Play::check_sword_hurting()
{
    const int kidFrame = kid_.frame;
    if (kidFrame == 0 || (kidFrame >= 219 && kidFrame <= 228))
        return;
    loadshad_and_opp();
    check_hurting();
    saveshad_and_opp();
    loadkid_and_opp();
    check_hurting();
    savekid_and_opp();
}

// check_sword_hurt (1000:47d4): who was hit (action 99) is hurt
void Play::check_sword_hurt()
{
    if (guard_.action == 99) {
        if (kid_.action == 99)
            kid_.action = 1;
        loadshad();
        hurt_by_sword();
        saveshad();
        guardRefrac_ = exe_->word(uint16_t(kRefracTimer + guardSkill_ * 2));
    } else if (kid_.action == 99) {
        loadkid();
        hurt_by_sword();
        savekid();
    }
}

// hurt_by_sword (1000:46cd)
void Play::hurt_by_sword()
{
    if (char_.alive >= 0)
        return;
    bool dies;
    if (char_.sword == 2) {
        // The skeleton is never hurt
        dies = char_.charid != 4 && take_hp(1);
        if (!dies)
            seqtbl_offset_char(0x4A);
    } else {
        take_hp(100);
        seqtbl_offset_char(0x55);
        dies = true;
    }
    if (dies) {
        int distance = 0;
        if (get_tile_behind_char() == kEmpty && (distance = distance_to_edge_weight()) > 3) {
            // Killed at the edge: pushed off
            char_.x = uint8_t(char_dx_forward(distance - 20));
            load_fram_det_col();
            ++char_.currRow;
            seqtbl_offset_char(0x51);
            play_sound(char_.charid == 0 ? 0x0D : 0x0C);
            play_seq();
            return;
        }
        seqtbl_offset_char(0x55);
        if (char_.charid != 0 && char_.direction < 0 && (currTile2_ == kGate || get_tile_at_char() == kGate)) {
            char_.x = uint8_t(x_bump(tileCol_ - (currTile2_ != kGate ? 1 : 0)) + 7);
            char_.x = uint8_t(char_dx_forward(10));
        }
    }
    char_.y = uint8_t(y_land(char_.currRow));
    char_.fallY = 0;
    play_sound(char_.charid == 0 ? 0x0D : 0x0C);
    play_seq();
}

// check_hurting (1000:4856): the strike of Char at Opp: blocked, or a hit
void Play::check_hurting()
{
    if (char_.sword != 2 || char_.currRow != opp_.currRow)
        return;
    const int frame = char_.frame;
    if (frame != 0x99 && frame != 0x9A)
        return;
    const int distance = char_opp_dist();
    if (distance >= 0 && distance < 29 && (opp_.frame == 0xA1 || opp_.frame == 0x96)) {
        // Blocked
        opp_.frame = 0xA1;
        if (char_.charid != 0)
            justblocked_ = 4;
        seqtbl_offset_char(0x45);
        play_seq();
    } else if (char_.frame == 0x9A) {
        const int minimum = opp_.sword < 2 ? 8 : 12;
        const int now = char_opp_dist();
        if (now >= minimum && now < 29)
            opp_.action = 99;
    }
    if (char_.frame == 0x9A && opp_.frame != 0xA1 && opp_.action != 99)
        play_sound(0x0B);   // a strike in the air
}

// check_sword_vs_sword (1000:1516)
void Play::check_sword_vs_sword()
{
    if (kid_.frame == 0xA7 || guard_.frame == 0xA7)
        play_sound(0x0A);
}

} // namespace pop1dos
