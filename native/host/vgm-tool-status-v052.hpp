#pragma once
#include "renderer-identity.hpp"
// Read-only recognition of the approved bundled renderer; never execute it.
namespace v052 {
inline nlohmann::json rendererStatus(const std::filesystem::path &app) {
  nlohmann::json result={{"name","MSXVGM2WAV.EXE"},{"present",false},{"valid",false},{"message","VGM再生に必要な同梱ファイルが見つかりません。アプリを展開し直してください。"}};
  try {
    const auto file=app/L"msxvgm2wav.exe";
    if(!std::filesystem::is_regular_file(file))return result;
    result["present"]=true;
    // Bound the read; a file with the expected name alone is not recognition.
    const auto size=std::filesystem::file_size(file);
    if(!size || size>16*1024*1024){result["message"]="同梱ファイルの内容が一致しません。アプリを展開し直してください。";return result;}
    const auto hash=native_audio::sha(native_audio::bytes(file,16*1024*1024));
    const bool valid=hash==renderer_identity::SHA256;
    result["valid"]=valid;
    result["message"]=valid?"認識済み":"同梱ファイルの内容が一致しません。アプリを展開し直してください。";
  } catch (...) {result["valid"]=false;result["message"]="確認できません";}
  return result;
}
}
