#pragma once

#include <Arduino.h>
#include <array>
#include <cstddef>
#include <cstdint>

namespace device_store {

// Hard-coded device limit for now.
constexpr size_t MAX_DEVICES = 20;

// Includes the NUL terminator; maximum 31 characters.
constexpr size_t NAME_LEN = 32;

// Packed record stored as a single NVS blob per device.
struct DeviceRecord {
    uint8_t ip[4];
    uint8_t mac[6];
    char name[NAME_LEN];
};

static_assert(sizeof(DeviceRecord) == 42,
              "DeviceRecord layout is persisted in NVS");

// Loads the record from slot (0..MAX_DEVICES-1). Returns false if missing or
// invalid.
bool load(uint8_t slot, DeviceRecord &out);

// Saves rec to slot (0..MAX_DEVICES-1). The name is forced to be NUL
// terminated.
bool save(uint8_t slot, const DeviceRecord &rec);

// Removes the record from slot.
bool remove(uint8_t slot);

// Returns the first unused slot, or -1 if all MAX_DEVICES slots are occupied.
int find_free_slot();

// Saves rec into the first free slot. Returns the slot index or -1 on failure.
int add(const DeviceRecord &rec);

// Loads all valid records in slot order into out (up to max_records).
// Returns the number of records loaded.
size_t load_all(DeviceRecord *out, size_t max_records);

// Removes all device records.
bool clear();

}  // namespace device_store
