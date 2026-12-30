#include "device_store.h"

#include <Preferences.h>

namespace deviceStore {

static const char *PREF_NAMESPACE = "devices";

static void makeKey(uint8_t slot, char *key, size_t keyLen) {
    snprintf(key, keyLen, "d%u", static_cast<unsigned>(slot));
}

static bool validSlot(uint8_t slot) { return slot < MAX_DEVICES; }

bool load(uint8_t slot, DeviceRecord &out) {
    if (!validSlot(slot)) {
        return false;
    }

    char key[8];
    makeKey(slot, key, sizeof(key));

    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
        return false;
    }

    const bool ok =
        prefs.getBytesLength(key) == sizeof(DeviceRecord) &&
        prefs.getBytes(key, &out, sizeof(out)) == sizeof(out);
    prefs.end();

    if (!ok) {
        return false;
    }

    // Ensure a corrupt/truncated name cannot run past the buffer.
    out.name[NAME_LEN - 1] = '\0';
    return true;
}

bool save(uint8_t slot, const DeviceRecord &rec) {
    if (!validSlot(slot)) {
        return false;
    }

    DeviceRecord sanitized = rec;
    sanitized.name[NAME_LEN - 1] = '\0';

    char key[8];
    makeKey(slot, key, sizeof(key));

    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, false)) {
        return false;
    }

    const bool ok = prefs.putBytes(key, &sanitized, sizeof(sanitized)) ==
                    sizeof(sanitized);
    prefs.end();
    return ok;
}

bool remove(uint8_t slot) {
    if (!validSlot(slot)) {
        return false;
    }

    char key[8];
    makeKey(slot, key, sizeof(key));

    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, false)) {
        return false;
    }

    const bool ok = prefs.remove(key);
    prefs.end();
    return ok;
}

int findFreeSlot() {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
        return 0;
    }

    for (uint8_t slot = 0; slot < MAX_DEVICES; slot++) {
        char key[8];
        makeKey(slot, key, sizeof(key));
        if (!prefs.isKey(key)) {
            prefs.end();
            return slot;
        }
    }

    prefs.end();
    return -1;
}

int add(const DeviceRecord &rec) {
    const int slot = findFreeSlot();
    if (slot < 0) {
        return -1;
    }
    if (!save(static_cast<uint8_t>(slot), rec)) {
        return -1;
    }
    return slot;
}

size_t loadAll(DeviceRecord *out, size_t maxRecords) {
    if (out == nullptr || maxRecords == 0) {
        return 0;
    }

    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
        return 0;
    }

    size_t count = 0;
    for (uint8_t slot = 0; slot < MAX_DEVICES && count < maxRecords; slot++) {
        char key[8];
        makeKey(slot, key, sizeof(key));

        if (prefs.getBytesLength(key) != sizeof(DeviceRecord)) {
            continue;
        }
        if (prefs.getBytes(key, &out[count], sizeof(DeviceRecord)) !=
            sizeof(DeviceRecord)) {
            continue;
        }

        out[count].name[NAME_LEN - 1] = '\0';
        count++;
    }

    prefs.end();
    return count;
}

bool clear() {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, false)) {
        return false;
    }
    const bool ok = prefs.clear();
    prefs.end();
    return ok;
}

}  // namespace deviceStore
