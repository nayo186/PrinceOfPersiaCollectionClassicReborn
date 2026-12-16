#pragma once

// The work RAM the game's turn uses (the Apple II original's names), shared
// by play.cpp and playControl.cpp.

#include <cstdint>

namespace pop1snes {
namespace playRam {

// The character being moved (Apple II: Char), 16 bytes from $0457; the
// prince's own copy (Kid) at $0467, the opponent's (Shad) at $0477
constexpr uint32_t kChar = 0x7e0457;
constexpr uint32_t kKid = 0x7e0467;
constexpr uint32_t CharPosn = 0x7e0457;
constexpr uint32_t CharX = 0x7e0458;
constexpr uint32_t CharY = 0x7e0459;
constexpr uint32_t CharFace = 0x7e045a;
constexpr uint32_t CharBlockX = 0x7e045b;
constexpr uint32_t CharBlockY = 0x7e045c;
constexpr uint32_t CharAction = 0x7e045d;
constexpr uint32_t CharXVel = 0x7e045e;
constexpr uint32_t CharYVel = 0x7e045f;
constexpr uint32_t CharSeq = 0x7e0460;      // 2 bytes, in bank 02
constexpr uint32_t CharScrn = 0x7e0462;
constexpr uint32_t CharRepeat = 0x7e0463;
constexpr uint32_t CharID = 0x7e0464;
constexpr uint32_t CharSword = 0x7e0465;
constexpr uint32_t CharLife = 0x7e0466;
constexpr uint32_t VisScrn = 0x7e0506;      // the room on the screen
constexpr uint32_t kStartScrn = 0x7ff110;   // the level's start: room, place, facing
constexpr uint32_t kSeqTable = 0x02e9a7;    // 01:ae42: the sequences' addresses
constexpr uint32_t kFrameTable = 0x028000;  // 01:b2e5: 6 bytes a frame
constexpr uint32_t kGuardFrameTable = 0x0285a0;  // 01:b255: the guards' sword frames
constexpr uint32_t kBlockLeft = 0x01ece5;   // 01:b607 (+5): the columns' left x
constexpr uint32_t kFloorY = 0x01ecff;      // 01:e093: the rows' floor y
constexpr uint32_t kFloorYBelow = 0x01ecfe; // 01:a9bb: FloorY - 1 (indexed by row + 1)
constexpr uint32_t kAhead = 0x01ea7c;       // 01:b335: -1 / +1 by facing (+1: behind)
constexpr uint32_t kRowPlace = 0x01ea90;    // 01:af0e: a row's first place
constexpr uint32_t kXInBlock = 0x01eae0;    // 01:b45c: x - 7 -> x in its block
constexpr uint32_t kXBlock = 0x01ebe0;      // 01:b462: x - 7 -> its column
// $04bc-$04c0: the character's frame entry (01:b194); the controls
constexpr uint32_t FrameImage = 0x7e04bc, FrameSword = 0x7e0516, FrameDx = 0x7e04bd;
constexpr uint32_t FrameDy = 0x7e04be, Fcheck = 0x7e04bf, FrameSwordX = 0x7e04c0;
constexpr uint32_t JSTKX = 0x7e0551, JSTKY = 0x7e0552, clrF = 0x7e0511, clrB = 0x7e0512;
constexpr uint32_t clrU = 0x7e0513, clrD = 0x7e0514, clrbtn = 0x7e0515, btn = 0x7e0572;
constexpr uint32_t rjumpflag = 0x7e064f;
constexpr int OofVelocity = 0x16, DeathVelocity = 0x21;
// Sequences (01:ae42's numbers)
constexpr int stepfall = 0x07, stepfall2 = 0x13, jumpfall = 0x12, rjumpfall = 0x15;
constexpr int fightfall = 0x51, patchfall = 0x68, softland = 0x11, medland = 0x14;
constexpr int hardland = 0x16, landengarde = 0x3f, standup = 0x31, crawl = 0x4f;

// The moving objects (Apple II: MOVER): the list of those in motion (from 1;
// 0 the current one) and the falling floors
constexpr uint32_t TransCount = 0x7e04d2, TransCurrent = 0x7e04d3;
constexpr uint32_t TransPlace = 0x7e0697, TransScrn = 0x7e06b7, TransState = 0x7e06d7;
constexpr uint32_t ObjModifier = 0x7e058c;   // the current object's modifier
constexpr uint32_t LinkIndex = 0x7e058f, ButtonObject = 0x7e0590;
constexpr uint32_t ButtonTimers = 0x7ff2a4;  // a button's link: its timer (bits 0-4)
constexpr uint32_t Links = 0x7ff1a4;         // the links: place (bits 0-4), room, last (bit 7)
constexpr uint32_t MobCount = 0x7e0535;
constexpr uint32_t MobX = 0x7e06f7, MobY = 0x7e0707, MobScrn = 0x7e0717;
constexpr uint32_t MobVel = 0x7e0727, MobLife = 0x7e0737, MobRow = 0x7e0747;
constexpr uint32_t Random = 0x7e0524;
constexpr uint32_t EdgeWait = 0x7e055d;   // turns the room's edges are not checked yet (01:8122)
constexpr uint32_t TestMode = 0x7e106f;   // 1 asked for by the password SPCCMD!, 2 on (02:e4c7)
constexpr uint32_t ExitOpen = 0x7e04c1;
constexpr uint32_t KidBlockY = 0x7e046c, KidLife = 0x7e0476;
// The other character while one moves (Apple II: Op), 16 bytes from $0487
constexpr uint32_t OpPosn = 0x7e0487, OpX = 0x7e0488, OpY = 0x7e0489, OpFace = 0x7e048a;
constexpr uint32_t OpBlockY = 0x7e048c, OpAction = 0x7e048d, OpScrn = 0x7e0492;
constexpr uint32_t OpID = 0x7e0494, OpSword = 0x7e0495, OpLife = 0x7e0496;
constexpr uint32_t gotsword = 0x7e0532, offguard = 0x7e04c5, EnemyAlert = 0x7e050e;
} // namespace playRam
} // namespace pop1snes
