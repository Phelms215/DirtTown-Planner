// Everything on the plan of one map: one record for each thing and each stretch of line or road. A plan is one file.
#pragma once
#include "data.h"
#include "rest.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace plan {
enum class State { planned, built, damaged };
struct Piece {
    uint32_t id = 0;
    std::string type, layer;                                       // "mymod.pump", and the section it is in
    State state = State::planned;
    double at[3] = {}; float yaw = 0;
    std::vector<uint32_t> ends;                                    // a line: the two pieces it joins
    std::string plan;                                              // the drawing it is on
    Table more;                                                    // notes, its own and other mods', written as "x." keys
    bool operator==(const Piece& o) const;
};
struct Need { std::string item; double amount; };                  // what building one takes

class Pieces {
public:
    uint32_t Add(Piece p);                                         // gives it its id. 0: an end is not there
    void Put(const Piece& p);                                      // back under the id it had, for undo
    bool Remove(uint32_t id);                                      // and any line that hung on it
    void Sweep();                                                  // takes away lines that lost an end
    const Piece* Get(uint32_t id) const;
    Piece* Edit(uint32_t id);                                      // counts as a change
    const std::map<uint32_t, Piece>& All() const { return pieces; }
    unsigned Changes() const { return changes; }                   // no two plans have the same number, unless one is a copy of the other: what was worked out for it can be kept
    void Clear() { pieces.clear(); rest = {}; top = {}; odd = 0; next = 1; changes = Next(); }

    // What stands in the world goes with the game's save, but the plan is kept at once. So a piece that was built remembers
    // what it was before, until the game has been saved. If the player goes back to the save instead, it is that again.
    bool Turn(uint32_t id, State now);
    void Settle();                                                 // the game was saved
    int Revert();                                                  // the map was opened again without a save in between. Returns how many went back

    // A blueprint: pieces relative to a point, to put down again somewhere else
    std::string Copy(const std::vector<uint32_t>& ids, double x, double z) const;
    // y not a number: at no height yet, for Rest() in edit.h to bring down on the ground
    bool Paste(const std::string& blueprint, double x, double y, double z, float yaw, const std::string& drawing, std::vector<uint32_t>* out, std::string* why);
    static bool Read(const std::string& blueprint, std::map<uint32_t, Piece>* out, std::string* why);

    std::string Save() const;
    bool Load(const std::string& text, std::string* why);         // what it cannot read of it goes back into the file as it was. false: it is no plan at all
    size_t Odd() const { return odd; }                            // how many pieces that is
private:
    std::map<uint32_t, Piece> pieces; Rest rest; Table top; size_t odd = 0; uint32_t next = 1; unsigned changes = 0; static unsigned Next();
};
const char* Word(State s);

// Undo and redo. Wrap each thing the player does in Begin and End
class History {
public:
    void Begin(const Pieces& all);
    bool End(const Pieces& all);                                   // false: nothing changed, so there is nothing to undo
    void Cancel(Pieces& all);                                      // in place of End: all is again as it was at Begin
    const std::map<uint32_t, Piece>& Before() const { return start; }
    void Merge();                                                  // the last two become one, as turning a wheel is one thing done
    bool Undo(Pieces& all);
    bool Redo(Pieces& all);
    size_t Undos() const { return done.size(); }
    size_t Redos() const { return undone.size(); }
    void Clear() { done.clear(); undone.clear(); }
private:
    struct Was { bool had = false, has = false; Piece before, after; };
    using Step = std::map<uint32_t, Was>;
    static void Apply(Pieces& all, const Step& s, bool back);
    Step Changed(const Pieces& all) const;
    std::map<uint32_t, Piece> start; std::vector<Step> done, undone;
};
}
