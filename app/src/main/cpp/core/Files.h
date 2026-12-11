// core/Files.h - saving a downloaded attachment. Desktop: the user's Downloads folder. Android: the app's external
// storage "Download" folder (Files app -> Android/data/<package>/files/Download); a MediaStore/SAF bridge via JNI
// would put it in the shared Downloads folder.
#pragma once
#include <string>
namespace om::files {
bool saveDownload(const std::string& name, const std::string& data, std::string& pathOrError);
}
