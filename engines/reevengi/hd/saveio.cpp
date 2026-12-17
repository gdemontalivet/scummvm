/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/saveio.h"
namespace Reevengi {
namespace HD {
static bool readSlot(Common::SaveFileManager &manager, const Common::String &name, ProgressState &state) {
	manager.clearError(); Common::InSaveFile *file = manager.openForLoading(name);
	if (!file) return false;
	Common::Array<byte> data;
	const int64 size = file->size();
	// The decoder owns the version/size/CRC whitelist. Keep the read bounded
	// without accidentally excluding intermediate native save generations.
	if (size >= 44 && size <= kProgressSaveSize) data.resize(size);
	const bool read = !data.empty() && file->read(data.data(),data.size()) == data.size() && !file->err();
	delete file; Common::String error;
	return read && decodeProgress(data,state,error);
}
static int newestSlot(Common::SaveFileManager &manager, const char *prefix, ProgressState states[2]) {
	const bool a = readSlot(manager,Common::String(prefix)+"-a.sav",states[0]);
	const bool b = readSlot(manager,Common::String(prefix)+"-b.sav",states[1]);
	if (!a && !b) return -1;
	return b && (!a || states[1].sequence > states[0].sequence) ? 1 : 0;
}
bool loadProgressPair(Common::SaveFileManager &manager, const char *prefix, ProgressState &state) {
	ProgressState states[2]; const int slot = newestSlot(manager,prefix,states);
	if (slot < 0) return false;
	state = states[slot]; return true;
}
bool writeProgressPair(Common::SaveFileManager &manager, const char *prefix, const ProgressState &source,
		ProgressState &saved, Common::String &error) {
	ProgressState states[2]; const int newest = newestSlot(manager,prefix,states), slot = newest == 0 ? 1 : 0;
	ProgressState candidate = source; candidate.sequence = newest < 0 ? 1 : states[newest].sequence+1;
	Common::Array<byte> data;
	if (!candidate.sequence) { error = "Native save sequence exhausted"; return false; }
	if (!encodeProgress(candidate,data,error)) return false;
	const Common::String name = Common::String(prefix)+(slot ? "-b.sav" : "-a.sav");
	manager.clearError(); Common::OutSaveFile *file = manager.openForSaving(name);
	if (!file) { error = "Cannot open native save for writing"; return false; }
	const bool complete = file->write(data.data(),data.size()) == data.size();
	file->finalize(); const bool written = complete && !file->err(); delete file;
	ProgressState check; Common::Array<byte> encoded;
	if (!written || !readSlot(manager,name,check) || !encodeProgress(check,encoded,error) ||
	    encoded.size() != data.size() || memcmp(encoded.data(),data.data(),data.size())) {
		const bool removed = manager.removeSavefile(name);
		error = removed ? "Native save could not be verified; previous save preserved" :
			"Native save could not be verified; failed generation could not be removed";
		return false;
	}
	saved = check; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
