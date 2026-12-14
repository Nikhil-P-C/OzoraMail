// core/Files.h - saving a downloaded attachment. Desktop: the user's Downloads folder. Android: the app's external
// media folder: Android/media/<package>/Download (visible in the Files app, no permission needed); Android/data/... is only a
// fallback because Android 11+ hides it. A MediaStore bridge via JNI would put files in the shared Downloads folder.
#pragma once
#include <string>
namespace om::files {
bool saveDownload(const std::string& name, const std::string& data, std::string& pathOrError);
}
