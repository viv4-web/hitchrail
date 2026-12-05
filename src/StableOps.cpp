#include "StableOps.h"

#include "Config.h"
#include "HorseInfo.h"
#include "HorseSnapshot.h"
#include "Log.h"
#include "ReleaseProbe.h"
#include "Storage.h"

namespace hr::StableOps {

namespace {

std::string fingerprintOf(const storage::HorseRecord& r) {
    std::string outfit;
    if (r.stats.is_object() && r.stats.contains("outfit") && r.stats["outfit"].is_string()) outfit = r.stats["outfit"].get<std::string>();
    return horse::fingerprint(r.model, outfit, r.gender == 1, r.components);
}

}  // namespace

Outcome store() {
    Outcome o;
    if (!testBuildAllowed(o.message)) {
        HR_INFO("Store refused: %s", o.message.c_str());
        return o;
    }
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
    // No duplicates in Hitchrail: a horse with the same fingerprint is already stored. Its record is untouched.
    const std::string fp = fingerprintOf(snap.record);
    snap.record.stats["fingerprint"] = horse::fingerprintId(fp);
    HR_INFO("Store: fingerprint %s = %s", snap.record.stats["fingerprint"].get<std::string>().c_str(), fp.c_str());
    for (const storage::HorseRecord& other : Storage::data().horses) {
        if (fingerprintOf(other) != fp) continue;
        o.message = "This horse is already in your stable (" + other.name + ", stored " + horse::dateOnly(other.storedAt) + ")";
        HR_INFO("Store refused: same fingerprint as stored record '%s'", other.id.c_str());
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
    // Probe: try the runtime release natives and log the game's getters, then delete the entity as before.
    ReleaseProbe::run(stored.horse);
    const bool removed = HorseSnapshot::removeFromWorld(stored.horse);
    ReleaseProbe::afterDelete(stored.horse);
    if (removed) {
        HR_INFO("Store: horse removed from the world (record '%s')", stored.id.c_str());
        return o;
    }
    ReleaseProbe::reclaim(stored.horse);
    // The horse is still there: undo the record so it exists once, not twice.
    const bool undone = Storage::remove(stored.id);
    HR_ERROR("Store: could not remove the horse from the world; record '%s' %s", stored.id.c_str(), undone ? "rolled back" : "COULD NOT be rolled back");
    o.ok = false;
    o.message = undone ? "Could not take the horse away, it stays with you" : "Could not take the horse away; it is also in your stable file";
    return o;
}

bool testBuildAllowed(std::string& message) {
    // 0.1.0-log1 is a read-only logging build: Store and Take out are switched off (no store, no delete, no spawn).
    message = "This test build only logs horses; Store and Retrieve are switched off";
    return false;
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
