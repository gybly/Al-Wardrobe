// Letak semua berkas, dicari dari letak .asi ini. Tidak ada folder yang ditulis mati.
//   <game>/plugins/<mod>.asi, <game>/plugins/AlWardrobe/ (punya mod), <game>/data/<profil>/saves, <game>/logs/launcher.log
#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include <algorithm>
namespace tempat{
namespace fs=std::filesystem;
fs::path module(){HMODULE m=nullptr;wchar_t p[2048]{};GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&module,&m);GetModuleFileNameW(m,p,2047);return p;}
std::string text(const fs::path& p){return p.generic_string();}
struct Tree{fs::path asi,home,game,profile;};
// profil yang save-nya paling baru ditulis
fs::path newest(const fs::path& data){
 std::error_code e;fs::path best;auto when=fs::file_time_type::min();
 for(fs::directory_iterator i(data,e),end;!e&&i!=end;i.increment(e)){std::error_code x;auto s=i->path()/"saves";if(!fs::is_directory(s,x))continue;
  auto t=fs::file_time_type::min();for(fs::recursive_directory_iterator k(s,x),kend;!x&&k!=kend;k.increment(x)){std::error_code y;if(k->is_regular_file(y)){auto w=k->last_write_time(y);if(!y)t=std::max(t,w);}}
  if(best.empty()||t>when)best=i->path(),when=t;}
 return best;
}
Tree find(const fs::path& asi){Tree t;t.asi=asi;t.home=asi.parent_path()/"AlWardrobe";t.game=asi.parent_path().parent_path();t.profile=newest(t.game/"data");std::error_code e;fs::create_directories(t.home,e);return t;}
// simpan 15 cadangan terbaru yang dibuat mod ini
void prune(const fs::path& folder,size_t keep=15){
 std::error_code e;std::vector<fs::path> v;for(fs::directory_iterator i(folder,e),end;!e&&i!=end;i.increment(e)){auto n=i->path().filename().string();if(n.size()==20&&n.rfind("save-",0)==0&&n[13]=='-')v.push_back(i->path());}
 std::sort(v.begin(),v.end());for(size_t i=0;i+keep<v.size();i++)fs::remove_all(v[i],e);
}
}
