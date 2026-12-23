#pragma once

#include <string>

#include "sndfile.h"

namespace AV{
    /**
    Opens audio files for libsndfile. On Android res:// files are packed inside the apk rather than
    on the filesystem, so those are read from the asset manager through libsndfile's virtual io.
    */
    namespace AudioFile{
        SNDFILE* open(const std::string& path, SF_INFO* info);
        void close(SNDFILE* file);
    }
}
