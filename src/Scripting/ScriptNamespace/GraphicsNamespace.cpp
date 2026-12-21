#include "GraphicsNamespace.h"

#include "Ogre.h"
#include "OgreRoot.h"
#include "OgreRenderSystem.h"
#include "OgreTextureGpuManager.h"
#include "OgreResourceGroupManager.h"
#include "OgreMeshManager2.h"
#include "OgreHighLevelGpuProgramManager.h"
#include "OgreStagingTexture.h"
#include "Vao/OgreVaoManager.h"

#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/TextureUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/StagingTextureUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/AsyncTextureTicketUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/GPUProgramUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/MaterialUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/MeshUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/OgreBufferUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/VertexElementVecUserData.h"
#include "Scripting/ScriptNamespace/Classes/Ogre/Graphics/VertexArrayObjectUserData.h"

#include "System/Util/Random/PatternHelper.h"

#include <sqstdblob.h>
#include <limits>
#include <string>
#include <cstring>

namespace AV{

    SQInteger GraphicsNamespace::createTexture(HSQUIRRELVM vm){
        const SQChar* textureName;
        sq_getstring(vm, 2, &textureName);

        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();

        Ogre::TextureGpu* tex = 0;
        WRAP_OGRE_ERROR(
            tex = manager->createTexture(textureName, Ogre::GpuPageOutStrategy::Discard, Ogre::TextureFlags::RenderToTexture, Ogre::TextureTypes::Type2D);
        )

        tex->setPixelFormat(Ogre::PFG_RGBA32_FLOAT);
        TextureUserData::textureToUserData(vm, tex, true);

        return 1;
    }

    SQInteger GraphicsNamespace::getStagingTexture(HSQUIRRELVM vm){
        SQInteger width, height, depth, slices;
        SQInteger pixelFormat;

        sq_getinteger(vm, 2, &width);
        sq_getinteger(vm, 3, &height);
        sq_getinteger(vm, 4, &depth);
        sq_getinteger(vm, 5, &slices);
        sq_getinteger(vm, 6, &pixelFormat);

        Ogre::uint32 w = static_cast<Ogre::uint32>(width);
        Ogre::uint32 h = static_cast<Ogre::uint32>(height);
        Ogre::uint32 d = static_cast<Ogre::uint32>(depth);
        Ogre::uint32 s = static_cast<Ogre::uint32>(slices);

        if(pixelFormat <= 0 || pixelFormat >= Ogre::PFG_COUNT){
            return sq_throwerror(vm, "Invalid pixel format provided");
        }
        if(depth <= 0){
            return sq_throwerror(vm, "Depth must be greater than 0.");
        }
        if(slices <= 0){
            return sq_throwerror(vm, "Slices must be greater than 0.");
        }
        Ogre::PixelFormatGpu format = static_cast<Ogre::PixelFormatGpu>(pixelFormat);

        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();

        Ogre::StagingTexture* tex = 0;
        WRAP_OGRE_ERROR(
            tex = manager->getStagingTexture(w, h, d, s, format);
        )

        StagingTextureUserData::StagingTextureToUserData(vm, tex);

        return 1;
    }

    SQInteger GraphicsNamespace::createAsyncTextureTicket(HSQUIRRELVM vm){
        SQInteger width, height;
        SQInteger pixelFormat;

        sq_getinteger(vm, 2, &width);
        sq_getinteger(vm, 3, &height);
        sq_getinteger(vm, 4, &pixelFormat);

        if(width <= 0 || height <= 0){
            return sq_throwerror(vm, "Width and height must be greater than 0.");
        }
        if(pixelFormat <= 0 || pixelFormat >= Ogre::PFG_COUNT){
            return sq_throwerror(vm, "Invalid pixel format provided");
        }
        Ogre::PixelFormatGpu format = static_cast<Ogre::PixelFormatGpu>(pixelFormat);

        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();

        Ogre::AsyncTextureTicket* ticket = 0;
        WRAP_OGRE_ERROR(
            ticket = manager->createAsyncTextureTicket(static_cast<Ogre::uint32>(width), static_cast<Ogre::uint32>(height), 1u, Ogre::TextureTypes::Type2D, format);
        )

        AsyncTextureTicketUserData::asyncTextureTicketToUserData(vm, ticket);

        return 1;
    }

    SQInteger GraphicsNamespace::createOrRetrieveTexture(HSQUIRRELVM vm){
        const SQChar* textureName;
        sq_getstring(vm, 2, &textureName);

        SQInteger pageOutStrategyValue;
        SQInteger textureFlagsValue;
        SQInteger textureTypeValue;
        sq_getinteger(vm, 3, &pageOutStrategyValue);
        sq_getinteger(vm, 4, &textureFlagsValue);
        sq_getinteger(vm, 5, &textureTypeValue);

        if(pageOutStrategyValue < Ogre::GpuPageOutStrategy::SaveToSystemRam ||
            pageOutStrategyValue > Ogre::GpuPageOutStrategy::AlwaysKeepSystemRamCopy){
            return sq_throwerror(vm, "Invalid GPU page-out strategy.");
        }
        if(textureFlagsValue < 0 ||
            textureFlagsValue > static_cast<SQInteger>(std::numeric_limits<Ogre::uint32>::max())){
            return sq_throwerror(vm, "Texture flags must fit in an unsigned 32-bit integer.");
        }
        if(textureTypeValue < Ogre::TextureTypes::Unknown ||
            textureTypeValue > Ogre::TextureTypes::Type3D){
            return sq_throwerror(vm, "Invalid texture type.");
        }

        const SQChar* resourceGroup = "";
        if(sq_gettop(vm) >= 6){
            sq_getstring(vm, 6, &resourceGroup);
        }

        Ogre::TextureGpu* tex = 0;
        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();
        WRAP_OGRE_ERROR(
            tex = manager->createOrRetrieveTexture(textureName,
                static_cast<Ogre::GpuPageOutStrategy::GpuPageOutStrategy>(pageOutStrategyValue),
                static_cast<Ogre::uint32>(textureFlagsValue),
                static_cast<Ogre::TextureTypes::TextureTypes>(textureTypeValue),
                resourceGroup
            );
        )

        TextureUserData::textureToUserData(vm, tex, true);

        return 1;
    }

    SQInteger GraphicsNamespace::destroyTexture(HSQUIRRELVM vm){
        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();

        Ogre::TextureGpu* outTex;
        bool userOwned, valid;
        SCRIPT_ASSERT_RESULT(TextureUserData::readTextureFromUserData(vm, 2, &outTex, &userOwned, &valid));
        if(!valid){
            return sq_throwerror(vm, "Texture is invalid.");
        }
        if(!userOwned){
            return sq_throwerror(vm, "This texture cannot be destroyed.");
        }

        manager->destroyTexture(outTex);

        return 0;
    }

    SQInteger GraphicsNamespace::getLoadedMeshes(HSQUIRRELVM vm){
        Ogre::ResourceGroupManager* man = Ogre::ResourceGroupManager::getSingletonPtr();
        Ogre::StringVector groupsVec = man->getResourceGroups();

        sq_newarray(vm, 0);
        for(const Ogre::String& group : groupsVec){
            Ogre::FileInfoListPtr vec = man->findResourceFileInfo(group, "*.mesh");

            Ogre::FileInfoList::const_iterator itEntry = vec->begin();
            Ogre::FileInfoList::const_iterator enEntry = vec->end();

            while(itEntry != enEntry){
                const Ogre::String& en = itEntry->basename;

                sq_pushstring(vm, en.c_str(), -1);
                sq_arrayinsert(vm, -2, 0);

                ++itEntry;
            }
        }

        return 1;
    }

    SQInteger GraphicsNamespace::getGpuProgramByName(HSQUIRRELVM vm){
        const SQChar* progName;
        sq_getstring(vm, 2, &progName);

        Ogre::HighLevelGpuProgramPtr prog = Ogre::HighLevelGpuProgramManager::getSingleton().getByName(progName);

        if(prog.isNull()){
            Ogre::String str("No GPU program found with name ");
            str += progName;
            return sq_throwerror(vm, str.c_str());
        }

        GPUProgramUserData::GPUProgramToUserData(vm, prog);

        return 1;
    }

    SQInteger GraphicsNamespace::getMaterialByName(HSQUIRRELVM vm){
        const SQChar* matName;
        sq_getstring(vm, 2, &matName);

        Ogre::MaterialPtr mat = Ogre::MaterialManager::getSingleton().getByName(matName);

        if(mat.isNull()){
            Ogre::String str("No material found with name ");
            str += matName;
            return sq_throwerror(vm, str.c_str());
        }

        MaterialUserData::MaterialToUserData(vm, mat);

        return 1;
    }

    SQInteger GraphicsNamespace::getLoadedTextures(HSQUIRRELVM vm){
        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();
        const Ogre::TextureGpuManager::ResourceEntryMap& entries = manager->getEntries();

        Ogre::TextureGpuManager::ResourceEntryMap::const_iterator itEntry = entries.begin();
        Ogre::TextureGpuManager::ResourceEntryMap::const_iterator enEntry = entries.end();

        sq_newarray(vm, 0);
        while(itEntry != enEntry){
            const Ogre::TextureGpuManager::ResourceEntry &entry = itEntry->second;

            sq_pushstring(vm, entry.name.c_str(), -1);
            sq_arrayinsert(vm, -2, 0);

            ++itEntry;
        }

        const Ogre::StringVector groupVec = Ogre::ResourceGroupManager::getSingleton().getResourceGroups();

        for(const Ogre::String& groupName : groupVec){
            if(groupName == "Internal") continue;
            Ogre::ResourceGroupManager::LocationList list = Ogre::ResourceGroupManager::getSingleton().getResourceLocationList(groupName);

            Ogre::ResourceGroupManager::LocationList::const_iterator listitEntry = list.begin();
            Ogre::ResourceGroupManager::LocationList::const_iterator listenEntry = list.end();
            while(listitEntry != listenEntry){
                const Ogre::ResourceGroupManager::ResourceLocation *entry = *listitEntry;
                Ogre::FileInfoListPtr strings = entry->archive->listFileInfo();
                for(const Ogre::FileInfo& e : *strings){
                    if(
                       e.filename.find(".png") == Ogre::String::npos &&
                       e.filename.find(".jpg") == Ogre::String::npos &&
                       e.filename.find(".dds") == Ogre::String::npos &&
                       e.filename.find(".jpeg") == Ogre::String::npos
                    ) continue;

                    sq_pushstring(vm, e.filename.c_str(), -1);
                    sq_arrayinsert(vm, -2, 0);
                }

                ++listitEntry;
            }
        }

        return 1;
    }

    SQInteger GraphicsNamespace::createManualMesh(HSQUIRRELVM vm){
        const SQChar* meshName;
        sq_getstring(vm, 2, &meshName);

        Ogre::String groupName = Ogre::ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME;
        if(sq_gettop(vm) >= 3){
            const SQChar* groupName = 0;
            sq_getstring(vm, 3, &groupName);
            groupName = groupName;
        }

        Ogre::MeshPtr mesh;
        WRAP_OGRE_ERROR(
            mesh = Ogre::MeshManager::getSingleton().createManual(meshName, groupName);
        )
        MeshUserData::MeshToUserData(vm, mesh);

        return 1;
    }
    SQInteger GraphicsNamespace::removeManualMesh(HSQUIRRELVM vm){
        const SQChar* meshName;
        sq_getstring(vm, 2, &meshName);

        WRAP_OGRE_ERROR(
            Ogre::MeshManager::getSingleton().remove(meshName);
        )

        return 0;
    }


    SQInteger GraphicsNamespace::createVertexBuffer(HSQUIRRELVM vm){

        Ogre::VertexElement2Vec* outVec;
        SCRIPT_CHECK_RESULT(VertexElementVecUserData::readVertexElementVecFromUserData(vm, 2, &outVec));

        SQInteger numVerts;
        sq_getinteger(vm, 3, &numVerts);
        //Stride is vestigial - Ogre derives it from the vertex elements. Read and ignored.
        //TODO remove stride if it's not used for anything.
        SQInteger strideSize;
        sq_getinteger(vm, 4, &strideSize);
        if(numVerts <= 0) return sq_throwerror(vm, "Number of vertices must be greater than 0.");

        SQUserPointer blobData = 0;
        if(SQ_FAILED(sqstd_getblob(vm, 5, &blobData))){
            return sq_throwerror(vm, "Unknown type passed as value.");
        }
        //NOTE!!!! This blobSize might be in bytes not floats.
        SQInteger blobSize = sqstd_getblobsize(vm, 5);

        //A buffer that's going to be re-uploaded each frame doesn't want a shadow
        //copy - upload() memcpys into it, doubling both the memory and the copy.
        SQBool keepAsShadow = SQTrue;
        if(sq_gettop(vm) >= 6) sq_getbool(vm, 6, &keepAsShadow);

        float *vertices = reinterpret_cast<float*>( OGRE_MALLOC_SIMD(blobSize, Ogre::MEMCATEGORY_GEOMETRY ) );

        memcpy(vertices, static_cast<float*>(blobData), blobSize);

        Ogre::VertexBufferPacked *vertexBuffer = 0;
        Ogre::RenderSystem *renderSystem = Ogre::Root::getSingletonPtr()->getRenderSystem();
        Ogre::VaoManager *vaoManager = renderSystem->getVaoManager();
        try{
            vertexBuffer = vaoManager->createVertexBuffer(*outVec, numVerts, Ogre::BT_DEFAULT, vertices, keepAsShadow == SQTrue);
        }catch(Ogre::Exception &e){
            vertexBuffer = 0;
            OGRE_FREE_SIMD(vertices, Ogre::MEMCATEGORY_GEOMETRY);
            return sq_throwerror(vm, e.getFullDescription().c_str());
        }

        //Ogre only takes ownership of the initial data when it's kept as the
        //shadow copy, so otherwise it's ours to release.
        if(keepAsShadow != SQTrue) OGRE_FREE_SIMD(vertices, Ogre::MEMCATEGORY_GEOMETRY);

        OgreBufferUserData::OgreBufferData data{vertexBuffer, OgreBufferUserData::OgreBufferType::vertexBuffer};
        OgreBufferUserData::OgreBufferToUserData(vm, &data);

        return 1;
    }

    template<typename A>
    SQInteger _createIndexBuffer(HSQUIRRELVM vm, Ogre::IndexType indexType, size_t numIndices, SQUserPointer blobData, SQInteger blobSize){
        const size_t requiredBytes = sizeof(A) * numIndices;
        if(static_cast<size_t>(blobSize) < requiredBytes){
            return sq_throwerror(vm, "The provided blob is smaller than the requested number of indices.");
        }

        A* faceIndices = reinterpret_cast<A*>(
              OGRE_MALLOC_SIMD(requiredBytes,
                               Ogre::MEMCATEGORY_GEOMETRY) );
        memcpy(faceIndices, blobData, requiredBytes);

        Ogre::IndexBufferPacked *indexBuffer = 0;
        Ogre::RenderSystem *renderSystem = Ogre::Root::getSingletonPtr()->getRenderSystem();
        Ogre::VaoManager *vaoManager = renderSystem->getVaoManager();
        try{
            indexBuffer = vaoManager->createIndexBuffer(indexType, numIndices, Ogre::BT_IMMUTABLE, faceIndices, true);
        }catch(Ogre::Exception &e){
            indexBuffer = 0;
            OGRE_FREE_SIMD(faceIndices, Ogre::MEMCATEGORY_GEOMETRY);
            return sq_throwerror(vm, e.getFullDescription().c_str());
        }

        OgreBufferUserData::OgreBufferData data{0, OgreBufferUserData::OgreBufferType::indexBuffer};
        data.indexBuffer = indexBuffer;
        OgreBufferUserData::OgreBufferToUserData(vm, &data);

        return 1;
    }

    bool GraphicsNamespace::writeFloatsFit(size_t blobSizeBytes, SQInteger offset, size_t count){
        if(offset < 0) return false;
        const size_t start = static_cast<size_t>(offset);
        return start <= blobSizeBytes && count <= (blobSizeBytes - start) / sizeof(float);
    }

    SQInteger GraphicsNamespace::writeFloats(HSQUIRRELVM vm){
        SQUserPointer blobData = 0;
        if(SQ_FAILED(sqstd_getblob(vm, 2, &blobData))){
            return sq_throwerror(vm, "writeFloats expects a blob.");
        }
        const SQInteger blobSize = sqstd_getblobsize(vm, 2);

        SQInteger offset;
        sq_getinteger(vm, 3, &offset);

        const SQInteger first = 4;
        const SQInteger top = sq_gettop(vm);
        const size_t count = static_cast<size_t>(top - first + 1);
        if(!writeFloatsFit(static_cast<size_t>(blobSize), offset, count)){
            return sq_throwerror(vm, "writeFloats would write outside the blob.");
        }

        //Checked before anything is written, so a failed call leaves the blob as it was.
        for(SQInteger i = first; i <= top; i++){
            const SQObjectType type = sq_gettype(vm, i);
            if(type != OT_FLOAT && type != OT_INTEGER){
                const std::string error = "writeFloats value " + std::to_string(i - first + 1) + " is not a number.";
                return sq_throwerror(vm, error.c_str());
            }
        }

        char* out = static_cast<char*>(blobData) + offset;
        for(SQInteger i = first; i <= top; i++){
            SQFloat value;
            sq_getfloat(vm, i, &value);
            const float f = static_cast<float>(value);
            memcpy(out, &f, sizeof(float));
            out += sizeof(float);
        }

        sq_pushinteger(vm, offset + static_cast<SQInteger>(count * sizeof(float)));
        return 1;
    }

    SQInteger GraphicsNamespace::createIndexBuffer(HSQUIRRELVM vm){

        SQInteger indexType;
        sq_getinteger(vm, 2, &indexType);

        if(indexType < 0 || indexType >= 2){
            return sq_throwerror(vm, "Invalid indice size, possible values are _IT_16BIT and _IT_32BIT");
        }
        Ogre::IndexType inType = static_cast<Ogre::IndexType>(indexType);

        SQUserPointer blobData = 0;
        if(SQ_FAILED(sqstd_getblob(vm, 3, &blobData))){
            return sq_throwerror(vm, "Unknown type passed as value.");
        }
        SQInteger blobSize = sqstd_getblobsize(vm, 3);

        SQInteger numIndices;
        sq_getinteger(vm, 4, &numIndices);
        if(numIndices <= 0) return sq_throwerror(vm, "NumIndices must be greater than 0.");

        SQInteger result = 0;
        if(inType == Ogre::IT_32BIT){
            result = _createIndexBuffer<Ogre::uint32>(vm, inType, static_cast<size_t>(numIndices), blobData, blobSize);
        }else{
            result = _createIndexBuffer<Ogre::uint16>(vm, inType, static_cast<size_t>(numIndices), blobData, blobSize);
        }

        return result;
    }

    SQInteger GraphicsNamespace::createVertexArrayObject(HSQUIRRELVM vm){
        OgreBufferUserData::OgreBufferData vertBuffer;
        SCRIPT_CHECK_RESULT(OgreBufferUserData::readOgreBufferFromUserData(vm, 2, &vertBuffer));

        OgreBufferUserData::OgreBufferData indexBuffer;
        SCRIPT_CHECK_RESULT(OgreBufferUserData::readOgreBufferFromUserData(vm, 3, &indexBuffer));

        SQInteger operationType;
        sq_getinteger(vm, 4, &operationType);
        if(operationType < 0 || operationType > Ogre::OT_TRIANGLE_FAN){
            return sq_throwerror(vm, "Invalid operation type.");
        }
        Ogre::OperationType opType = static_cast<Ogre::OperationType>(operationType);

        Ogre::RenderSystem *renderSystem = Ogre::Root::getSingletonPtr()->getRenderSystem();
        Ogre::VaoManager *vaoManager = renderSystem->getVaoManager();

        Ogre::VertexBufferPackedVec vertexBuffers;
        vertexBuffers.push_back(vertBuffer.vertexBuffer);
        Ogre::VertexArrayObject* vao = vaoManager->createVertexArrayObject(vertexBuffers, indexBuffer.indexBuffer, opType);

        VertexArrayObjectUserData::VertexArrayObjectToUserData(vm, vao);

        return 1;
    }

    SQInteger GraphicsNamespace::createVertexElementVec(HSQUIRRELVM vm){
        Ogre::VertexElement2Vec* elemVec = new Ogre::VertexElement2Vec;
        VertexElementVecUserData::VertexElementVecObjectToUserData(vm, elemVec);

        return 1;
    }

    SQInteger GraphicsNamespace::waitForStreamingCompletion(HSQUIRRELVM vm){
        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();
        manager->waitForStreamingCompletion();

        return 0;
    }

    SQInteger GraphicsNamespace::genPerlinNoiseTexture(HSQUIRRELVM vm){
        const SQChar* textureName;
        sq_getstring(vm, 2, &textureName);

        SQInteger width, height;
        sq_getinteger(vm, 3, &width);
        sq_getinteger(vm, 4, &height);
        if(width <= 0 || height <= 0){
            return sq_throwerror(vm, "Width and height must be greater than 0");
        }

        SQFloat frequency = 0.1;
        SQInteger depth = 4;
        if(sq_gettop(vm) >= 5){
            sq_getfloat(vm, 5, &frequency);
        }
        if(sq_gettop(vm) >= 6){
            sq_getinteger(vm, 6, &depth);
        }

        Ogre::TextureGpuManager* manager = Ogre::Root::getSingletonPtr()->getRenderSystem()->getTextureGpuManager();

        Ogre::TextureGpu* tex = 0;
        WRAP_OGRE_ERROR(
            tex = manager->createTexture(textureName, Ogre::GpuPageOutStrategy::Discard, Ogre::TextureFlags::ManualTexture, Ogre::TextureTypes::Type2D);
        )
        tex->setPixelFormat(Ogre::PFG_D32_FLOAT);
        tex->setResolution(static_cast<Ogre::uint32>(width), static_cast<Ogre::uint32>(height));
        tex->scheduleTransitionTo(Ogre::GpuResidency::Resident);

        Ogre::StagingTexture *stagingTexture = manager->getStagingTexture(tex->getWidth(), tex->getHeight(), tex->getDepth(), tex->getNumSlices(), tex->getPixelFormat());
        stagingTexture->startMapRegion();
        Ogre::TextureBox texBox = stagingTexture->mapRegion(tex->getWidth(), tex->getHeight(), tex->getDepth(), tex->getNumSlices(), tex->getPixelFormat());

        //Write the values over.
        float* pDest = static_cast<float*>(texBox.at(0, 0, 0));
        PatternHelper::GenPerlinNoise((int)width, (int)height, pDest, (float)frequency, (int)depth);

        stagingTexture->stopMapRegion();
        stagingTexture->upload(texBox, tex, 0, 0, 0, false);
        manager->removeStagingTexture( stagingTexture );
        stagingTexture = 0;

        TextureUserData::textureToUserData(vm, tex, true);

        return 1;
    }

    /**SQNamespace
    @name _graphics
    @desc Exposes functions to access graphical functions, for instance textures.
    */
    void GraphicsNamespace::setupNamespace(HSQUIRRELVM vm){
        /**SQFunction
        @name createTexture
        @desc Create a texture by name. Throws an error if that texture already exists.
        @param1:String: The name of the texture to create.
        */
        ScriptUtils::addFunction(vm, createTexture, "createTexture", 2, ".s");
        /**SQFunction
        @name getStagingTexture
        @desc Get a staging texture, which can be used to upload texture data from the CPU to GPU.
        @param1:Integer: width
        @param2:Integer: height
        @param3:Integer: depth
        @param4:Integer: slices
        @param5:PixelFormat: Pixel format
        */
        ScriptUtils::addFunction(vm, getStagingTexture, "getStagingTexture", 6, ".iiiii");
        /**SQFunction
        @name createAsyncTextureTicket
        @desc Create a ticket, which copies a render texture's pixels to the CPU, usually without waiting on the GPU.
        Keep the one you make and reuse it: it owns a buffer the GPU writes into. @see docs/texture-readback.md
        @param1:Integer: width of the texture it will download.
        @param2:Integer: height of the texture it will download.
        @param3:PixelFormat: Pixel format of the texture it will download.
        @return: An async texture ticket.
        */
        ScriptUtils::addFunction(vm, createAsyncTextureTicket, "createAsyncTextureTicket", 4, ".iii");
        /**SQFunction
        @name createOrRetrieveTexture
        @desc Creates a texture by name, or returns the existing texture with that name.
        @param1:String: Texture name.
        @param2:GpuPageOutStrategy: Page-out strategy.
        @param3:Integer: Bitwise combination of texture flags.
        @param4:TextureType: Initial texture type.
        @param5:String: Optional resource group; defaults to Ogre's blank resource group.
        */
        ScriptUtils::addFunction(vm, createOrRetrieveTexture, "createOrRetrieveTexture", -5, ".siiis");
        /**SQFunction
        @name destroyTexture
        @desc Destroy a texture by handle. Must be a user editable texture or an error will be thrown.
        @param1:String: The name of the texture to create.
        */
        ScriptUtils::addFunction(vm, destroyTexture, "destroyTexture", 2, ".u");
        /**SQFunction
        @name getLoadedTextures
        @desc Returns a list of every texture which is currently registered to the texture manager.
        @return: A list of textures loaded, containing strings.
        */
        ScriptUtils::addFunction(vm, getLoadedTextures, "getLoadedTextures");

        ScriptUtils::addFunction(vm, getLoadedMeshes, "getLoadedMeshes");
        /**SQFunction
        @name getGpuProgramByName
        @desc Obtain a handle to a GPUProgram by its name.
        @param1:String: The name identifier of the gpu program.
        @returns:The found GPU program. An error is thrown if nothing is found.
        */
        ScriptUtils::addFunction(vm, getGpuProgramByName, "getGpuProgramByName", 2, ".s");
        /**SQFunction
        @name createManualMesh
        @desc Create a mesh object to be populated through code, i.e not loaded from a mesh file.
        @param1:String: The resource name
        @param2:String: The resource group
        @returns: A mesh object
        */
        ScriptUtils::addFunction(vm, createManualMesh, "createManualMesh", -2, ".ss");
        /**SQFunction
        @name removeManualMesh
        @desc Remove a manual mesh created previously.
        @param1:String: The resource name
        */
        ScriptUtils::addFunction(vm, removeManualMesh, "removeManualMesh", 2, ".s");
        /**SQFunction
        @name createVertexBuffer
        @desc Create a vertex buffer object.
        @param1:VertexElemVec: VertexElemVec to describe the packing of the vertices.
        @param2:Integer: Number of vertices.
        @param3:Integer: Stride size. Ignored - Ogre derives the stride from the vertex elements.
        @param4:DataBlob: Blob of data containing the vertice data.
        @param5:Boolean: Whether to keep a CPU shadow copy of the data. Defaults to true. Pass false for buffers you intend to re-upload often.
        @returns: A populated vertex buffer.
        */
        ScriptUtils::addFunction(vm, createVertexBuffer, "createVertexBuffer", -5, ".uiixb");
        /**SQFunction
        @name createIndexBuffer
        @desc Create an index buffer object.
        @param1:IndexBufferType: Define _IT_16BIT or _IT_32BIT bits for the buffer.
        @param2:DataBlob: Indice data.
        @param3:Integer: Num indices.
        @returns: A populated index buffer.
        */
        ScriptUtils::addFunction(vm, createIndexBuffer, "createIndexBuffer", 4, ".ixi");
        /**SQFunction
        @name createVertexElemVec
        @desc Create a vertex element vector object
        @returns: A vertexElementVec object.
        */
        ScriptUtils::addFunction(vm, createVertexElementVec, "createVertexElemVec");
        /**SQFunction
        @name createVertexArrayObject
        @desc Create a vertex array object.
        @returns: A populated VertexArrayObject.
        */
        ScriptUtils::addFunction(vm, createVertexArrayObject, "createVertexArrayObject", 4, ".uui");
        /**SQFunction
        @name genPerlinNoiseTexture
        @desc Generate a texture pre-populated with perlin noise.
        @param1:String: name of texture.
        @param2:Integer: width of texture.
        @param3:Integer: height of texture.
        @param4:float:Frequency of noise.
        @param5:integer:Depth of noise.
        @returns: A texture populated with perlin noise.
        */
        ScriptUtils::addFunction(vm, genPerlinNoiseTexture, "genPerlinNoiseTexture", -4, ".siini");
        /**SQFunction
        @name getMaterialByName
        @desc Obtain a handle to a material by its name.
        @param1:String: The name identifier of the material.
        @returns:The found material. An error is thrown if nothing is found.
        */
        ScriptUtils::addFunction(vm, getMaterialByName, "getMaterialByName", 2, ".s");
        /**SQFunction
        @name writeFloats
        @desc Write any number of values into a blob as 32 bit floats, starting at a byte offset. One call in place of a blob.writen per float, for script that fills vertex data every frame. The blob is never resized; nothing is written if any value would land outside it. The blob's own read/write position is neither read nor moved.
        @param1:DataBlob: The blob to write into.
        @param2:Integer: Byte offset of the first value.
        @param3:Float: The values, as many as needed. Integers are converted.
        @returns:The byte offset just past the last value written.
        */
        ScriptUtils::addFunction(vm, writeFloats, "writeFloats", -3, ".xi");

        ScriptUtils::addFunction(vm, waitForStreamingCompletion, "waitForStreamingCompletion");
    }

    void GraphicsNamespace::setupConstants(HSQUIRRELVM vm){
        /**SQConstant
        @name _IT_16BIT
        @desc 16 bit index buffer indice size.
        */
        ScriptUtils::declareConstant(vm, "_IT_16BIT", (SQInteger)Ogre::IT_16BIT);
        /**SQConstant
        @name _IT_32BIT
        @desc 32 bit index buffer indice size.
        */
        ScriptUtils::declareConstant(vm, "_IT_32BIT", (SQInteger)Ogre::IT_32BIT);

        ScriptUtils::declareConstant(vm, "_OT_POINT_LIST", Ogre::OT_POINT_LIST);
        ScriptUtils::declareConstant(vm, "_OT_LINE_LIST", Ogre::OT_LINE_LIST);
        ScriptUtils::declareConstant(vm, "_OT_LINE_STRIP", Ogre::OT_LINE_STRIP);
        ScriptUtils::declareConstant(vm, "_OT_TRIANGLE_LIST", Ogre::OT_TRIANGLE_LIST);
        ScriptUtils::declareConstant(vm, "_OT_TRIANGLE_STRIP", Ogre::OT_TRIANGLE_STRIP);
        ScriptUtils::declareConstant(vm, "_OT_TRIANGLE_FAN", Ogre::OT_TRIANGLE_FAN);

        //GPU page-out strategies---------
        ScriptUtils::declareConstant(vm, "_GPU_PAGE_OUT_STRATEGY_SAVE_TO_SYSTEM_RAM", Ogre::GpuPageOutStrategy::SaveToSystemRam);
        ScriptUtils::declareConstant(vm, "_GPU_PAGE_OUT_STRATEGY_DISCARD", Ogre::GpuPageOutStrategy::Discard);
        ScriptUtils::declareConstant(vm, "_GPU_PAGE_OUT_STRATEGY_ALWAYS_KEEP_SYSTEM_RAM_COPY", Ogre::GpuPageOutStrategy::AlwaysKeepSystemRamCopy);

        //Texture flags---------
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_NONE", 0);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_NOT_TEXTURE", Ogre::TextureFlags::NotTexture);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_RENDER_TO_TEXTURE", Ogre::TextureFlags::RenderToTexture);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_UAV", Ogre::TextureFlags::Uav);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_ALLOW_AUTOMIPMAPS", Ogre::TextureFlags::AllowAutomipmaps);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_AUTOMIPMAPS_AUTO", Ogre::TextureFlags::AutomipmapsAuto);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_MSAA_EXPLICIT_RESOLVE", Ogre::TextureFlags::MsaaExplicitResolve);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_REINTERPRETABLE", Ogre::TextureFlags::Reinterpretable);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_PREFERS_LOADING_FROM_FILE_AS_SRGB", Ogre::TextureFlags::PrefersLoadingFromFileAsSRGB);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_RENDER_WINDOW_SPECIFIC", Ogre::TextureFlags::RenderWindowSpecific);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_REQUIRES_TEXTURE_FLIPPING", Ogre::TextureFlags::RequiresTextureFlipping);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_MANUAL_TEXTURE", Ogre::TextureFlags::ManualTexture);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_AUTOMATIC_BATCHING", Ogre::TextureFlags::AutomaticBatching);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_POOL_OWNER", Ogre::TextureFlags::PoolOwner);
        ScriptUtils::declareConstant(vm, "_TEXTURE_FLAG_DISCARDABLE_CONTENT", Ogre::TextureFlags::DiscardableContent);

        //Texture types---------
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_UNKNOWN", Ogre::TextureTypes::Unknown);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_1D", Ogre::TextureTypes::Type1D);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_1D_ARRAY", Ogre::TextureTypes::Type1DArray);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_2D", Ogre::TextureTypes::Type2D);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_2D_ARRAY", Ogre::TextureTypes::Type2DArray);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_CUBE", Ogre::TextureTypes::TypeCube);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_CUBE_ARRAY", Ogre::TextureTypes::TypeCubeArray);
        ScriptUtils::declareConstant(vm, "_TEXTURE_TYPE_3D", Ogre::TextureTypes::Type3D);

        //Pixel formats---------
        ScriptUtils::declareConstant(vm, "_PFG_RGBA32_FLOAT", Ogre::PFG_RGBA32_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA32_UINT", Ogre::PFG_RGBA32_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA32_SINT", Ogre::PFG_RGBA32_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_RGB32_FLOAT", Ogre::PFG_RGB32_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_RGB32_UINT", Ogre::PFG_RGB32_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RGB32_SINT", Ogre::PFG_RGB32_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_RGBA16_FLOAT", Ogre::PFG_RGBA16_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA16_UNORM", Ogre::PFG_RGBA16_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA16_UINT", Ogre::PFG_RGBA16_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA16_SNORM", Ogre::PFG_RGBA16_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA16_SINT", Ogre::PFG_RGBA16_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_RG32_FLOAT", Ogre::PFG_RG32_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_RG32_UINT", Ogre::PFG_RG32_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RG32_SINT", Ogre::PFG_RG32_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_D32_FLOAT_S8X24_UINT", Ogre::PFG_D32_FLOAT_S8X24_UINT);

        ScriptUtils::declareConstant(vm, "_PFG_R10G10B10A2_UNORM", Ogre::PFG_R10G10B10A2_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R10G10B10A2_UINT", Ogre::PFG_R10G10B10A2_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_R11G11B10_FLOAT", Ogre::PFG_R11G11B10_FLOAT);

        ScriptUtils::declareConstant(vm, "_PFG_RGBA8_UNORM", Ogre::PFG_RGBA8_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA8_UNORM_SRGB", Ogre::PFG_RGBA8_UNORM_SRGB);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA8_UINT", Ogre::PFG_RGBA8_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA8_SNORM", Ogre::PFG_RGBA8_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RGBA8_SINT", Ogre::PFG_RGBA8_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_RG16_FLOAT", Ogre::PFG_RG16_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_RG16_UNORM", Ogre::PFG_RG16_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RG16_UINT", Ogre::PFG_RG16_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RG16_SNORM", Ogre::PFG_RG16_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RG16_SINT", Ogre::PFG_RG16_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_D32_FLOAT", Ogre::PFG_D32_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_R32_FLOAT", Ogre::PFG_R32_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_R32_UINT", Ogre::PFG_R32_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_R32_SINT", Ogre::PFG_R32_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_D24_UNORM", Ogre::PFG_D24_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_D24_UNORM_S8_UINT", Ogre::PFG_D24_UNORM_S8_UINT);

        ScriptUtils::declareConstant(vm, "_PFG_RG8_UNORM", Ogre::PFG_RG8_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RG8_UINT", Ogre::PFG_RG8_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_RG8_SNORM", Ogre::PFG_RG8_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_RG8_SINT", Ogre::PFG_RG8_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_R16_FLOAT", Ogre::PFG_R16_FLOAT);
        ScriptUtils::declareConstant(vm, "_PFG_D16_UNORM", Ogre::PFG_D16_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R16_UNORM", Ogre::PFG_R16_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R16_UINT", Ogre::PFG_R16_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_R16_SNORM", Ogre::PFG_R16_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R16_SINT", Ogre::PFG_R16_SINT);

        ScriptUtils::declareConstant(vm, "_PFG_R8_UNORM", Ogre::PFG_R8_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R8_UINT", Ogre::PFG_R8_UINT);
        ScriptUtils::declareConstant(vm, "_PFG_R8_SNORM", Ogre::PFG_R8_SNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R8_SINT", Ogre::PFG_R8_SINT);
        ScriptUtils::declareConstant(vm, "_PFG_A8_UNORM", Ogre::PFG_A8_UNORM);
        ScriptUtils::declareConstant(vm, "_PFG_R1_UNORM", Ogre::PFG_R1_UNORM);
        //---------
    }
}
