#include "AudioFile.h"

#ifdef TARGET_ANDROID
    #include <android/asset_manager.h>
    #include <mutex>
    #include <unordered_map>
    #include "System/FileSystem/FilePath.h"
#endif

namespace AV{
namespace AudioFile{

#ifdef TARGET_ANDROID
    static std::mutex sAssetsMutex;
    static std::unordered_map<SNDFILE*, AAsset*> sAssets;

    static sf_count_t assetLength(void* userData){
        return AAsset_getLength64(static_cast<AAsset*>(userData));
    }
    static sf_count_t assetSeek(sf_count_t offset, int whence, void* userData){
        return AAsset_seek64(static_cast<AAsset*>(userData), offset, whence);
    }
    static sf_count_t assetRead(void* ptr, sf_count_t count, void* userData){
        return AAsset_read(static_cast<AAsset*>(userData), ptr, static_cast<size_t>(count));
    }
    static sf_count_t assetWrite(const void*, sf_count_t, void*){
        return 0;
    }
    static sf_count_t assetTell(void* userData){
        AAsset* asset = static_cast<AAsset*>(userData);
        return AAsset_getLength64(asset) - AAsset_getRemainingLength64(asset);
    }
#endif

    SNDFILE* open(const std::string& path, SF_INFO* info){
        SNDFILE* file = sf_open(path.c_str(), SFM_READ, info);
#ifdef TARGET_ANDROID
        if(file || !FilePath::mAssetManager) return file;

        AAsset* asset = AAssetManager_open(FilePath::mAssetManager, path.c_str(), AASSET_MODE_RANDOM);
        if(!asset) return nullptr;

        static SF_VIRTUAL_IO assetIo = {assetLength, assetSeek, assetRead, assetWrite, assetTell};
        *info = {};
        file = sf_open_virtual(&assetIo, SFM_READ, info, asset);
        if(!file){
            AAsset_close(asset);
            return nullptr;
        }
        std::lock_guard<std::mutex> lock(sAssetsMutex);
        sAssets[file] = asset;
#endif
        return file;
    }

    void close(SNDFILE* file){
        if(!file) return;
        sf_close(file);
#ifdef TARGET_ANDROID
        std::lock_guard<std::mutex> lock(sAssetsMutex);
        auto it = sAssets.find(file);
        if(it != sAssets.end()){
            AAsset_close(it->second);
            sAssets.erase(it);
        }
#endif
    }

}
}
