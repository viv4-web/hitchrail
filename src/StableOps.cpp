#include "StableOps.h"

#include "Config.h"
#include "HorseSnapshot.h"
#include "Log.h"
#include "Storage.h"

namespace hr::StableOps {

Outcome store() {
    Outcome o;
    if (Storage::full()) {
        o.message = "Your stable is full (" + std::to_string(Storage::count()) + " of " + std::to_string(config().maxHorses) + ")";
        HR_INFO("Store refused: %s", o.message.c_str());
        return o;
    }
    HorseSnapshot::Result snap = HorseSnapshot::take();
    if (!snap.ok) {
        o.message = snap.error;
        HR_INFO("Store refused: %s", o.message.c_str());
        return o;
    }
    if (!Storage::upsert(snap.record)) {
        o.message = "Could not save the stable file, your horse stays with you";
        HR_ERROR("Store failed: the record could not be written, horse kept");
        return o;
    }
    HR_INFO("Store: full record\n%s", storage::serialize([&] { storage::Data d; d.horses.push_back(snap.record); return d; }()).c_str());
    o.ok = true;
    o.id = snap.record.id;
    o.horse = snap.horse;
    o.message = snap.record.name + " stored";
    return o;
}

Outcome completeStore(const Outcome& stored) {
    Outcome o = stored;
    if (HorseSnapshot::removeFromWorld(stored.horse)) {
        HR_INFO("Store: horse removed from the world (record '%s')", stored.id.c_str());
        return o;
    }
    // The horse is still there: undo the record so it exists once, not twice.
    const bool undone = Storage::remove(stored.id);
    HR_ERROR("Store: could not remove the horse from the world; record '%s' %s", stored.id.c_str(), undone ? "rolled back" : "COULD NOT be rolled back");
    o.ok = false;
    o.message = undone ? "Could not take the horse away, it stays with you" : "Could not take the horse away; it is also in your stable file";
    return o;
}

bool release(const std::string& id, std::string& message) {
    const storage::HorseRecord* r = Storage::find(id);
    if (!r) {
        message = "That horse is no longer in the stable";
        return false;
    }
    const std::string name = r->name;
    if (!Storage::remove(id)) {
        message = "Could not save the stable file, nothing was released";
        return false;
    }
    HR_INFO("Release: '%s' (%s) deleted", name.c_str(), id.c_str());
    message = name + " released";
    return true;
}

}  // namespace hr::StableOps
