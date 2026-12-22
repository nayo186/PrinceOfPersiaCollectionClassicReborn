// The princess's scene (see princessScene.h)

#include "core/pop1towns/princessScene.h"

#include <cmath>

#include <algorithm>

#include "core/pop1towns/picture.h"
#include "core/pop1towns/unpack.h"

namespace pop1towns {

namespace {
// MAIN.COM is loaded at 1000:0100: its byte n is at file offset n - 0x100
constexpr size_t kLoadedAt = 0x100;
constexpr size_t kSequences = 0xb6c6;     // 0x75 words: where each sequence starts
constexpr int kSequenceCount = 0x75;
constexpr size_t kFrames = 0xc7a4;        // the princess's and Jaffar's frames, 6 bytes each
constexpr size_t kTableOf = 0x5bd2;       // 8 bytes: the picture table of a frame
constexpr size_t kHourglassImages = 0xb04d;
constexpr size_t kFlameX = 0xb056;        // ended by a negative byte
constexpr size_t kFlameY = 0xb059;
constexpr size_t kFlameState = 0xb05b;
constexpr size_t kFlameImages = 0xb660;   // 18 frames
constexpr size_t kFlashColours = 0xb6a6;  // 8 words
constexpr int kFlameFrames = 0x12;
// The tables of the frames: 0-3 the kid's, 5 the first one loaded
// (CHTAB6), 6 the next
constexpr int kFirstTable = 5;
// Where things are drawn: the room at row 8, the characters' x from pixel
// 40 in steps of 4 and their rows from 8; the room is 0x96 x 0x188
constexpr int kRoomAt = 0x280;
constexpr int kPlayAt = 0x285;
constexpr int kPlayWidth = 0x96;
constexpr int kPlayHeight = 0x188;
// VCLIP.DAT: 0x46 byte columns of 0x180 rows (1000:a3ac)
constexpr int kFrontColumns = 0x46;
constexpr int kFrontRows = 0x180;
// The dissolve to page 0 (1000:ad8a): 16 steps of 3 frames
constexpr int kDissolveSteps = 16;
constexpr int kDissolveFrames = 3;

// The frames: the kid's and the mouse's, the princess's and Jaffar's
constexpr size_t kKidFrames = 0xc0c0;
} // namespace

bool PrincessScene::load(const GameCd& cd, std::string& error)
{
    main_ = cd.mainProgram();
    if (main_.size() + kLoadedAt < kFrames + 0x200) {
        error = "MAIN.COM of the CD is too short";
        return false;
    }
    const char* const names[2] = {"CHTAB6.DAT", "CHTAB7.DAT"};
    for (size_t k = 0; k < 2; ++k) {
        std::vector<uint8_t> packed, unpacked;
        if (!cd.diskFile(names[k], packed) || !unpackFile(packed, unpacked) || !tables_[k].load(std::move(unpacked))) {
            error = std::string("A file of the princess's scene cannot be read (") + names[k] + ")";
            return false;
        }
    }
    if (!cd.diskFile("PROOM.DAT", room_) || !cd.diskFile("VCLIP.DAT", front_)) {
        error = "A file of the princess's scene is missing (PROOM.DAT or VCLIP.DAT)";
        return false;
    }
    for (size_t k = 0; k < flameState_.size(); ++k)
        flameState_[k] = main_[kFlameState - kLoadedAt + k];
    return true;
}

void PrincessScene::setSequence(Actor& actor, int sequence) const
{
    const int k = sequence - 1;
    if (k < 0 || k >= kSequenceCount)
        return;
    const size_t at = kSequences - kLoadedAt + size_t(k) * 2;
    actor.sequence = size_t(main_[at] | main_[at + 1] << 8);
}

void PrincessScene::advance(Actor& actor)
{
    auto byte = [&]() -> uint8_t {
        const size_t at = actor.sequence++ - kLoadedAt;
        return at < main_.size() ? main_[at] : 0;
    };
    // At most a few hundred commands before a frame (a sequence that never
    // reaches one would hang the game)
    for (int guard = 0; guard < 1000; ++guard) {
        const uint8_t command = byte();
        if (command < 0xf1) {
            actor.frame = command;
            return;
        }
        switch (command) {
        case 0xff: {   // go to
            const uint8_t low = byte();
            actor.sequence = size_t(low | byte() << 8);
            break;
        }
        case 0xfe:     // turn round
            actor.direction ^= 0x80;
            break;
        case 0xfb: {   // forward (its x the other way when facing left)
            const int dx = int8_t(byte());
            actor.x += (actor.direction & 0x80) ? dx : -dx;
            break;
        }
        case 0xfa:     // down
            actor.y += int8_t(byte());
            break;
        case 0xf3: {   // an effect: a sound (1000:8866)
            const uint8_t n = byte();
            if (n >= 0xfc)
                sounds_.push_back(uint8_t(~n + 0x11));
            break;
        }
        case 0xf2: {   // a step's sound
            const uint8_t n = byte();
            if (n != 0 && n != 2)
                sounds_.push_back(n == 1 ? 8 : 0xc);
            break;
        }
        // The rest matter when playing, not in the scenes: a floor up or
        // down (0xfd, 0xfc), an action (0xf9), a place to go back to
        // (0xf8), a jump when the floor below is open (0xf7), a fall
        // (0xf6), the floor shaken (0xf5, 0xf4), the level's end (0xf1)
        case 0xf9:
            byte();
            break;
        case 0xf8:
        case 0xf7:
            byte();
            byte();
            break;
        default:
            break;
        }
    }
}

uint8_t PrincessScene::flameFrame(uint8_t last)
{
    // 1000:4e28: the game's second random numbers
    uint16_t v = random_;
    v = uint16_t(v << 1 | v >> 15);
    if (random_ & 0x80)
        v ^= 1;
    v = uint16_t((v + 1) ^ random_);
    random_ = v;
    uint8_t next = uint8_t(v ^ (v >> 8));
    // The same frame again or none of them: the one after the last
    if (next == last || next >= kFlameFrames) {
        next = uint8_t(last + 1);
        if (next >= kFlameFrames)
            next = 0;
    }
    return next;
}

void PrincessScene::addPicture(int kind, int x, int y, int image)
{
    // 1000:a745: from the first table; its bottom at row y * 2 (a row
    // lower for the flames)
    Drawn drawn;
    drawn.kind = kind;
    drawn.table = &tables_[0];
    drawn.image = image - 1;
    drawn.size = drawn.table->size(drawn.image);
    drawn.x = x;
    drawn.y = y * 2 - drawn.size.height + (kind < 2 ? 1 : 0);
    list_.push_back(drawn);
}

void PrincessScene::addFlames()
{
    // 1000:a69e: the two torches, each its next flame
    for (int kind = 0; kind < 2; ++kind) {
        size_t k = size_t(flame_ + 1);
        if (int8_t(main_[kFlameX - kLoadedAt + k]) < 0)
            k = 0;
        flame_ = int(k);
        const int x = main_[kFlameX - kLoadedAt + k];
        const int y = main_[kFlameY - kLoadedAt + k];
        flameState_[k] = flameFrame(flameState_[k]);
        addPicture(kind, x, y, main_[kFlameImages - kLoadedAt + flameState_[k]]);
    }
}

void PrincessScene::addActor(int kind, const Actor& actor)
{
    if (actor.frame == 0)
        return;
    // 1000:48e6 (the kid's and the mouse's frames, or the princess's and
    // Jaffar's), 1000:5b94: the frame's picture and its table
    const bool scenes = actor.kind >= 5 && actor.kind != 0x18;
    const size_t frame = (scenes ? kFrames : kKidFrames) - kLoadedAt + size_t(actor.frame - 1) * 6;
    const uint8_t picture = main_[frame + 1];
    const uint8_t place = main_[frame + 2];
    const int select = (picture >> 7) << 2 | place >> 6;
    const int table = main_[kTableOf - kLoadedAt + size_t(select)];
    const SpriteTable* drawnFrom = nullptr;
    if (table < 4)
        drawnFrom = kidTables_[size_t(table)];
    else if (table - kFirstTable >= 0 && table - kFirstTable < 2)
        drawnFrom = &tables_[size_t(table - kFirstTable)];
    if (drawnFrom == nullptr)
        return;   // another table, not loaded for this scene
    Drawn drawn;
    drawn.kind = kind;
    drawn.table = drawnFrom;
    drawn.image = (picture & 0x7f) - 1;
    if (drawn.image < 0)
        return;
    drawn.mirrored = (actor.direction & 0x80) != 0;
    drawn.size = drawn.table->size(drawn.image);
    // 1000:5c13: its left and top from the frame's offsets
    const int dx = int8_t(main_[frame + 3]);
    const int dy = int8_t(main_[frame + 4]);
    const int across = drawn.size.width * 2 - 1;
    const int x = drawn.mirrored ? actor.x - across + dx : actor.x - dx;
    const int y = actor.y * 2 - drawn.size.height + dy * 2;
    if (x >= 0xa0 || y >= 0x190 || (x < 0 && x + across < 0) || (y < 0 && y + drawn.size.height - 1 < 0))
        return;
    // 1000:a7e4
    if (x >= kPlayWidth || y >= kPlayHeight)
        return;
    drawn.x = x;
    drawn.y = y;
    list_.push_back(drawn);
}

void PrincessScene::buildList()
{
    list_.clear();
    addFlames();
    // 1000:a6eb: the sand falling in the hourglass
    if (sand_ >= 0) {
        sand_ = sand_ + 1 >= 3 ? 0 : sand_ + 1;
        if (hourglassTime_ < 8)
            addPicture(2, 0x46, 0x95 - hourglassTime_, sand_ + 0x16);
    }
    // 1000:a721: the hourglass
    if (hourglass_)
        addPicture(3, 0x42, 0x97, int8_t(main_[kHourglassImages - kLoadedAt + size_t(hourglassTime_)]));
    addActor(4, princess_);
    addActor(5, jaffar_);
}

void PrincessScene::keep(const Page& from, int page)
{
    // 1000:a55e: whole words (16 pixels) around each picture, inside the room
    std::vector<Kept>& kept = kept_[size_t(page)];
    kept.clear();
    for (const Drawn& d : list_) {
        Kept k;
        const int top = std::max(d.y, 0);
        k.rows = std::min(top + d.size.height, kPlayHeight) - top;
        const int left = std::max(d.x, 0);
        const int right = std::min(left + d.size.width * 2, kPlayWidth);
        k.words = ((right + 3) >> 2) - (left >> 2);
        k.at = top * kRowBytes + (left >> 2) * 2 + kPlayAt;
        if (k.rows < 0 || k.words < 0)
            k.rows = k.words = 0;
        for (size_t p = 0; p < 3; ++p)
            for (int row = 0; row < k.rows; ++row)
                for (int b = 0; b < k.words * 2; ++b)
                    k.bytes.push_back(from.planes[p][size_t(k.at + row * kRowBytes + b) & (kPageMemory - 1)]);
        kept.push_back(std::move(k));
    }
}

void PrincessScene::putBack(Page& to, int page)
{
    for (const Kept& k : kept_[size_t(page)]) {
        size_t at = 0;
        for (size_t p = 0; p < 3; ++p)
            for (int row = 0; row < k.rows; ++row)
                for (int b = 0; b < k.words * 2; ++b)
                    to.planes[p][size_t(k.at + row * kRowBytes + b) & (kPageMemory - 1)] = k.bytes[at++];
    }
    kept_[size_t(page)].clear();
}

void PrincessScene::drawList(Page& to) const
{
    // 1000:a5f0: only the pictures wholly in the room, or past its right
    // edge only (drawn up to the screen's)
    for (const Drawn& d : list_) {
        if (d.y < 0 || d.y + d.size.height > kPlayHeight || d.x < 0)
            continue;
        d.table->draw(to, screenMask_, d.image, 40 + 4 * d.x, 8 + d.y, d.mirrored);
    }
}

double PrincessScene::progress(double fraction) const
{
    if (phase_ != Phase::Waiting || stepFrames_ <= 0 || drawnNumber_[size_t(writePage_ ^ 1)] == 0)
        return -1;
    if (drawnNumber_[size_t(writePage_)] != drawnNumber_[size_t(writePage_ ^ 1)] + 1)
        return -1;
    return std::min(1.0, (frames_ + fraction) / double(stepFrames_));
}

void PrincessScene::anchor(const Drawn& d, double& x, double& y)
{
    x = 4.0 * d.x + std::max(0.0, d.table->middle(d.image, d.mirrored));
    y = d.y + d.size.height;
}

void PrincessScene::between(const Screen& screen, double progress, Page& target) const
{
    const size_t shown = size_t(writePage_ ^ 1);
    target = screen.pages[shown];
    // The background under the pictures, as the step found it
    for (const Kept& k : kept_[shown]) {
        size_t at = 0;
        for (size_t p = 0; p < 3; ++p)
            for (int row = 0; row < k.rows; ++row)
                for (int b = 0; b < k.words * 2; ++b)
                    target.planes[p][size_t(k.at + row * kRowBytes + b) & (kPageMemory - 1)] = k.bytes[at++];
    }
    for (const Drawn& d : drawn_[shown]) {
        int moveX = 0;
        int moveY = 0;
        if (d.kind >= 4) {
            // The same character on the next page, facing the same way
            for (const Drawn& next : drawn_[size_t(writePage_)]) {
                if (next.kind != d.kind || next.mirrored != d.mirrored)
                    continue;
                double fromX, fromY, toX, toY;
                anchor(d, fromX, fromY);
                anchor(next, toX, toY);
                if (std::abs(toX - fromX) <= 48 && std::abs(toY - fromY) <= 96) {
                    moveX = int(std::lround((toX - fromX) * progress));
                    moveY = int(std::lround((toY - fromY) * progress));
                }
                break;
            }
        }
        const int y = d.y + moveY;
        const int x = 4 * d.x + moveX;
        if (y < 0 || y + d.size.height > kPlayHeight || x < 0)
            continue;
        d.table->draw(target, screenMask_, d.image, 40 + x, 8 + y, d.mirrored);
    }
}

bool PrincessScene::hasScene(int level)
{
    switch (level) {
    case 0: case 2: case 4: case 6: case 8: case 9: case 12: case 15: case 16:
        return true;
    default:
        return false;
    }
}

int PrincessScene::songOf(int level)
{
    return level == 0 ? 0x13 : level == 0xf ? 0x15 : level == 0x10 ? 0x18 : 0x14;
}

int PrincessScene::hourglassOf(int minutes)
{
    return minutes < 6 ? 7 : minutes < 0xb ? 6 : minutes < 0x15 ? 5 : minutes < 0x29 ? 4 : 3;
}

void PrincessScene::startSequence(Actor& actor, int sequence)
{
    setSequence(actor, sequence);
    advance(actor);
}

void PrincessScene::placePrincess()
{
    princess_ = Actor{};
    princess_.kind = 5;
    princess_.x = 0x3e;
    princess_.y = 0x97;
    startSequence(princess_, 0x5e);
}

void PrincessScene::placeMouse()
{
    jaffar_ = Actor{};
    jaffar_.kind = 0x18;
    jaffar_.x = 0x8d;
    jaffar_.y = 0x98;
    startSequence(jaffar_, 0x69);
}

void PrincessScene::placeKid()
{
    jaffar_ = Actor{};
    jaffar_.kind = 0;
    jaffar_.x = 0xa6;
    jaffar_.y = 0x95;
    startSequence(jaffar_, 0x73);
}

void PrincessScene::setUp(int minutes)
{
    // 1000:a408: both characters gone, no sand nor hourglass
    jaffar_ = Actor{};
    princess_ = Actor{};
    sand_ = -1;
    hourglass_ = false;
    hourglassTime_ = 0;
    flashes_ = 0;
    flashColour_ = 0;
    flame_ = 0;
    speed_ = 0xc;
    // 1000:aab6: the hourglass by the time left, its sand falling
    const int glass = hourglassOf(minutes);
    const auto hourglass = [&](int time) {
        sand_ = 0;
        hourglassTime_ = time;
        hourglass_ = true;
    };
    int level = level_;
    if (level == 12 && glass < 7)
        level = 2;   // 1000:a9b9: more than five minutes left: the plain one
    switch (level) {
    case 0:
        // 1000:a860: Jaffar (1000:ab80) and the princess
        jaffar_.kind = 6;
        jaffar_.x = 0x95;
        jaffar_.y = 0x97;
        startSequence(jaffar_, 0x5f);
        placePrincess();
        script_ = {
            {Op::Steps, 0x17, 0},     {Op::Princess, 0x62, 0}, {Op::Steps, 0x19, 0},  {Op::Speed, 0xa, 0},
            {Op::Steps, 5, 0},        {Op::Other, 0x60, 0},    {Op::Steps, 6, 0},     {Op::Other, 0x61, 0},
            {Op::Steps, 0xa, 0},      {Op::Other, 0x60, 0},    {Op::Steps, 0x24, 0},  {Op::Other, 0x61, 0},
            {Op::Steps, 0x12, 0},     {Op::Other, 0x66, 0},    {Op::Steps, 1, 0},     {Op::Princess, 0x63, 0},
            {Op::Steps, 0xd, 0},      {Op::Hourglass, 0, 0},   {Op::Flash, 5, 7},     {Op::Speed, 0xa, 0},
            {Op::Steps, 5, 0},        {Op::Sand, 0, 0},        {Op::Steps, 8, 0},     {Op::Speed, 0xa, 0},
            {Op::Other, 0x64, 0},     {Op::Steps, 0x19, 0},    {Op::Hourglass, 1, 0}, {Op::Steps, 0x11, 0},
            {Op::Princess, 0x71, 0},  {Op::Steps, 0x24, 0},    {Op::EvenPage, 0, 0},  {Op::Steps, 0x24, 0},
        };
        break;
    case 2:
    case 6:
        // 1000:a94d: the princess waiting, facing right (1000:ab17)
        hourglass(glass);
        placePrincess();
        princess_.direction = 0x80;
        script_ = {{Op::Steps, 2, 0}, {Op::Steps, 0x32, 0}, {Op::Steps, 0x32, 0}};
        break;
    case 4:
        // 1000:a969: lying down (1000:ab1f)
        hourglass(glass);
        placePrincess();
        princess_.x = 0x1f;
        princess_.y = 0x8f;
        startSequence(princess_, 0x67);
        script_ = {{Op::Steps, 2, 0}, {Op::Steps, 0x32, 0}, {Op::Steps, 0x32, 0}};
        break;
    case 8:
        // 1000:aa80: the mouse comes to her (1000:ab6a, 1000:aae9)
        hourglass(glass);
        placePrincess();
        princess_.x = 0x48;
        princess_.y = 0x9a;
        startSequence(princess_, 0x6e);
        placeMouse();
        jaffar_.x = 0x56;
        startSequence(jaffar_, 0x6a);
        script_ = {{Op::Steps, 0x14, 0}, {Op::Other, 0x6b, 0},     {Op::Steps, 0x14, 0}, {Op::Princess, 0x6f, 0},
                   {Op::Steps, 0x14, 0}, {Op::Hide, 0, 0},         {Op::Steps, 0x32, 0}};
        break;
    case 9:
        // 1000:a985: the mouse goes (1000:ab35, 1000:aabf)
        hourglass(glass);
        placePrincess();
        princess_.direction = 0x80;
        princess_.x = 0x54;
        princess_.y = 0x9a;
        startSequence(princess_, 0x5e);
        placeMouse();
        jaffar_.x += 0xc;
        script_ = {{Op::Steps, 8, 0},    {Op::Princess, 0x70, 0}, {Op::Steps, 9, 0},
                   {Op::Other, 0x72, 0}, {Op::Steps, 0x32, 0},   {Op::Steps, 0x3a, 0}};
        break;
    case 12:
        // 1000:a9c0: five minutes left or less: she goes to the hourglass
        // (1000:ab4b)
        hourglass(glass);
        placePrincess();
        princess_.x = 0x66;
        script_ = {{Op::Steps, 2, 0},    {Op::Steps, 0x32, 0}, {Op::Princess, 0x62, 0},
                   {Op::Steps, 0xc, 0},  {Op::Steps, 0x14, 0}, {Op::Steps, 0x32, 0}};
        break;
    case 15:
        // 1000:aa12: the end: the kid comes in, she runs to him, the mouse
        // (1000:ab54)
        hourglass(glass);
        placePrincess();
        princess_.x = 0x4e;
        princess_.y = 0x95;
        startSequence(princess_, 0x6d);
        script_ = {{Op::Speed, 8, 0},     {Op::Steps, 8, 0},       {Op::Kid, 0, 0},       {Op::Steps, 0x12, 0},
                   {Op::Forward, 2, 0},   {Op::Other, 0xd, 0},     {Op::Steps, 0xc, 0},   {Op::Speed, 9, 0},
                   {Op::Princess, 0x6c, 0}, {Op::Steps, 0xb, 0},   {Op::Hide, 0, 0},      {Op::Steps, 9, 0},
                   {Op::Steps, 8, 0},     {Op::Mouse, 0, 0},       {Op::Steps, 0xc, 0},   {Op::Other, 0x72, 0},
                   {Op::Steps, 0x50, 0}};
        break;
    default:
        // 1000:a9ee: the time over: the hourglass empty, no one
        hourglass(glass);
        hourglass(8);
        script_ = {{Op::Speed, 0x16, 0}, {Op::Steps, 2, 0}, {Op::Steps, 0xa, 0}, {Op::Steps, 0x4a, 0}};
        break;
    }
}

void PrincessScene::start(Screen& screen, int level, int minutes, uint16_t random,
                          const std::array<const SpriteTable*, 4>& kidTables, bool sounds)
{
    drawnNumber_ = {};
    palette_ = screen.palette;
    level_ = level;
    random_ = random;
    kidTables_ = kidTables;
    soundsOn_ = sounds;
    sounds_.clear();
    // The presentation's (1000:a0c1): page 1 shown, page 0 written
    if (level == 0)
        screen.shown = 1;
    setUp(minutes);
    kept_[0].clear();
    kept_[1].clear();
    next_ = 0;
    stepsLeft_ = 0;
    // 1000:a268: page 0 cleared, the room drawn on page 1 (shown), what
    // stands in front of the characters (1000:a3c8: a byte column at a
    // time, a byte, or twice the same and how many in all; kept reversed)
    screen.pages[0].clear();
    screenMask_.assign(kPageBytes, 0xff);
    drawPicture(room_, screen.pages[1], kRoomAt);
    size_t in = 0;
    auto next = [&]() -> uint8_t { return in < front_.size() ? front_[in++] : 0; };
    auto put = [&](int column, int& row, uint8_t value) {
        screenMask_[size_t(kPlayAt + column + row * kRowBytes)] = uint8_t(~value);
        ++row;
    };
    for (int column = 0; column < kFrontColumns; ++column) {
        int row = 0;
        int left = kFrontRows;
        uint8_t last = next();
        put(column, row, last);
        if (--left == 0)
            continue;
        for (;;) {
            const uint8_t value = next();
            put(column, row, value);
            --left;
            if (left == 0)
                break;
            if (value != last) {
                last = value;
                continue;
            }
            // Twice the same: the run's length follows (2 of it are there)
            int more = next() - 2;
            if (more == 0) {
                if (--left == 0)   // as the game: one row less (1000:a3f3)
                    break;
                continue;
            }
            more &= 0xff;
            do {
                put(column, row, value);
                --left;
                --more;
            } while (left != 0 && more != 0);
            if (left == 0)
                break;
            last = next();
            put(column, row, last);
            if (--left == 0)
                break;
        }
    }
    // The pictures on page 1, the background under them kept for both pages
    buildList();
    keep(screen.pages[1], 1);
    keep(screen.pages[1], 0);
    drawList(screen.pages[1]);
    writePage_ = 1;
    phase_ = Phase::In;
    frames_ = 0;
}

void PrincessScene::step(Screen& screen)
{
    // 1000:a431: the characters' next frames
    if (jaffar_.frame != 0)
        advance(jaffar_);
    if (princess_.frame != 0)
        advance(princess_);
    // 1000:1025: a flash: the colours white (the colour 0 shows black on
    // the machine: it is the see-through one)
    if (flashes_ > 0) {
        const size_t at = kFlashColours - kLoadedAt + size_t(flashColour_) * 2;
        const uint16_t colour = uint16_t(main_[at] | main_[at + 1] << 8);
        for (size_t c = 1; c < screen.palette.size(); ++c)
            screen.palette[c] = colour;
    }
    // 1000:a48a: on the page not shown
    Page& page = screen.pages[size_t(writePage_)];
    putBack(page, writePage_);
    buildList();
    keep(page, writePage_);
    drawList(page);
    drawn_[size_t(writePage_)] = list_;
    drawnNumber_[size_t(writePage_)] = ++drawnCount_;
    // 1000:a7ff: the step's length
    stepFrames_ = speed_ / 4 + 4;
    phase_ = Phase::Waiting;
    frames_ = 0;
}

bool PrincessScene::nextStep(Screen& screen)
{
    while (stepsLeft_ == 0) {
        if (next_ >= script_.size()) {
            // 1000:a935: the presentation's: page 0 shown and written
            if (level_ == 0) {
                screen.shown = 0;
                writePage_ = 0;
            }
            phase_ = Phase::Done;
            return false;
        }
        const Command& c = script_[next_++];
        switch (c.op) {
        case Op::Steps:
            stepsLeft_ = c.value;
            break;
        case Op::Princess:   // 1000:a82c
            setSequence(princess_, c.value);
            break;
        case Op::Other:      // 1000:a826
            setSequence(jaffar_, c.value);
            break;
        case Op::HourglassSand:   // 1000:a852
            sand_ = 0;
            hourglassTime_ = c.value;
            hourglass_ = true;
            break;
        case Op::Hide:       // 1000:aa5a: no frame (not drawn)
            jaffar_.frame = 0;
            break;
        case Op::Forward:    // 1000:4a53
            jaffar_.x += (jaffar_.direction & 0x80) ? c.value : -c.value;
            break;
        case Op::Kid:
            placeKid();
            break;
        case Op::Mouse:      // 1000:aadc
            placeMouse();
            jaffar_.x += 0xc;
            jaffar_.y = 0x95;
            break;
        case Op::Speed:
            speed_ = c.value;
            break;
        case Op::Hourglass:  // 1000:a857
            hourglassTime_ = c.value;
            hourglass_ = true;
            break;
        case Op::Flash:
            flashes_ = c.value;
            flashColour_ = c.other;
            break;
        case Op::Sand:
            sand_ = 0;
            break;
        case Op::EvenPage:   // 1000:a922: a step more if page 1 is shown
            if (screen.shown != 0)
                stepsLeft_ = 1;
            break;
        }
    }
    --stepsLeft_;
    step(screen);
    return true;
}

bool PrincessScene::tick(Screen& screen)
{
    switch (phase_) {
    case Phase::In:
        // 1000:a306: page 1 dissolved to page 0 (not seen: page 1 is
        // shown), then page 0 shown and page 1 written
        if (frames_ % kDissolveFrames == 0)
            screen.dissolveIn(frames_ / kDissolveFrames);
        if (++frames_ < kDissolveSteps * kDissolveFrames)
            return true;
        screen.shown = 0;
        writePage_ = 1;
        return nextStep(screen);
    case Phase::Waiting:
        if (++frames_ < stepFrames_)
            return true;
        // 1000:a7ff: the page drawn shown, the other one written; then the
        // step's sounds (1000:88a9)
        std::swap(screen.shown, writePage_);
        if (soundsOn_ && onSound)
            for (int n : sounds_)
                onSound(n);
        sounds_.clear();
        if (flashes_ > 0) {
            // 1000:1074: the colours back for a frame
            --flashes_;
            screen.palette = palette_;
            phase_ = Phase::AfterFlash;
            return true;
        }
        return nextStep(screen);
    case Phase::AfterFlash:
        return nextStep(screen);
    case Phase::Done:
        break;
    }
    return false;
}

} // namespace pop1towns
