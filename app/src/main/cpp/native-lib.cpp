#include <jni.h>
#include <StormLib.h>

#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace {

void ThrowJavaException(JNIEnv *env, const char *className, const char *message)
{
    jclass exceptionClass = env->FindClass(className);
    if (exceptionClass != nullptr)
        env->ThrowNew(exceptionClass, message);
}

bool ReadFileSize(HANDLE file, uint64_t *size)
{
    DWORD high = 0;
    const DWORD low = SFileGetFileSize(file, &high);
    if (low == SFILE_INVALID_SIZE)
        return false;

    *size = (static_cast<uint64_t>(high) << 32) | low;
    return true;
}

} // namespace

extern "C" JNIEXPORT jobjectArray JNICALL
Java_com_hooligan_mpqtool_MainActivity_listMpqFiles(
    JNIEnv *env, jobject, jstring archivePathString)
{
    if (archivePathString == nullptr) {
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "Archive path is required");
        return nullptr;
    }

    const char *archivePath = env->GetStringUTFChars(archivePathString, nullptr);
    if (archivePath == nullptr)
        return nullptr;

    HANDLE archive = nullptr;
    if (!SFileOpenArchive(archivePath, 0, STREAM_FLAG_READ_ONLY, &archive)) {
        env->ReleaseStringUTFChars(archivePathString, archivePath);
        ThrowJavaException(env, "java/lang/IllegalStateException", "Could not open MPQ archive");
        return nullptr;
    }
    env->ReleaseStringUTFChars(archivePathString, archivePath);

    std::vector<std::string> files;
    SFILE_FIND_DATA findData = {};
    HANDLE search = SFileFindFirstFile(archive, "*", &findData, nullptr);
    if (search != nullptr) {
        try {
            do {
                files.emplace_back(findData.cFileName);
            } while (SFileFindNextFile(search, &findData));
        } catch (const std::bad_alloc &) {
            SFileFindClose(search);
            SFileCloseArchive(archive);
            ThrowJavaException(env, "java/lang/OutOfMemoryError", "Not enough memory to list MPQ files");
            return nullptr;
        }
        SFileFindClose(search);
    }
    SFileCloseArchive(archive);

    jclass stringClass = env->FindClass("java/lang/String");
    if (stringClass == nullptr)
        return nullptr;
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(files.size()), stringClass, nullptr);
    if (result == nullptr)
        return nullptr;

    for (jsize i = 0; i < static_cast<jsize>(files.size()); ++i) {
        const jstring fileName = env->NewStringUTF(files[static_cast<size_t>(i)].c_str());
        if (fileName == nullptr)
            return nullptr;
        env->SetObjectArrayElement(result, i, fileName);
        env->DeleteLocalRef(fileName);
        if (env->ExceptionCheck())
            return nullptr;
    }
    return result;
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_hooligan_mpqtool_MainActivity_getMpqFileSize(
    JNIEnv *env, jobject, jstring archivePathString, jstring fileNameString)
{
    if (archivePathString == nullptr || fileNameString == nullptr) {
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "Archive path and file name are required");
        return -1;
    }

    const char *archivePath = env->GetStringUTFChars(archivePathString, nullptr);
    if (archivePath == nullptr)
        return -1;
    const char *fileName = env->GetStringUTFChars(fileNameString, nullptr);
    if (fileName == nullptr) {
        env->ReleaseStringUTFChars(archivePathString, archivePath);
        return -1;
    }

    HANDLE archive = nullptr;
    HANDLE file = nullptr;
    const bool archiveOpened = SFileOpenArchive(archivePath, 0, STREAM_FLAG_READ_ONLY, &archive);
    env->ReleaseStringUTFChars(archivePathString, archivePath);
    if (!archiveOpened) {
        env->ReleaseStringUTFChars(fileNameString, fileName);
        ThrowJavaException(env, "java/lang/IllegalStateException", "Could not open MPQ archive");
        return -1;
    }

    const bool fileOpened = SFileOpenFileEx(archive, fileName, SFILE_OPEN_FROM_MPQ, &file);
    env->ReleaseStringUTFChars(fileNameString, fileName);
    if (!fileOpened) {
        SFileCloseArchive(archive);
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "File was not found in the MPQ archive");
        return -1;
    }

    uint64_t size = 0;
    const bool sizeRead = ReadFileSize(file, &size);
    SFileCloseFile(file);
    SFileCloseArchive(archive);
    if (!sizeRead) {
        ThrowJavaException(env, "java/lang/IllegalStateException", "Could not read MPQ file size");
        return -1;
    }
    if (size > static_cast<uint64_t>(INT64_MAX)) {
        ThrowJavaException(env, "java/lang/IllegalStateException", "MPQ file size exceeds supported range");
        return -1;
    }
    return static_cast<jlong>(size);
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_hooligan_mpqtool_MainActivity_readMpqFile(
    JNIEnv *env, jobject, jstring archivePathString, jstring fileNameString, jint maxBytes)
{
    if (archivePathString == nullptr || fileNameString == nullptr || maxBytes < 0) {
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "Invalid MPQ file read arguments");
        return nullptr;
    }

    const char *archivePath = env->GetStringUTFChars(archivePathString, nullptr);
    if (archivePath == nullptr)
        return nullptr;
    const char *fileName = env->GetStringUTFChars(fileNameString, nullptr);
    if (fileName == nullptr) {
        env->ReleaseStringUTFChars(archivePathString, archivePath);
        return nullptr;
    }

    HANDLE archive = nullptr;
    HANDLE file = nullptr;
    const bool archiveOpened = SFileOpenArchive(archivePath, 0, STREAM_FLAG_READ_ONLY, &archive);
    env->ReleaseStringUTFChars(archivePathString, archivePath);
    if (!archiveOpened) {
        env->ReleaseStringUTFChars(fileNameString, fileName);
        ThrowJavaException(env, "java/lang/IllegalStateException", "Could not open MPQ archive");
        return nullptr;
    }

    const bool fileOpened = SFileOpenFileEx(archive, fileName, SFILE_OPEN_FROM_MPQ, &file);
    env->ReleaseStringUTFChars(fileNameString, fileName);
    if (!fileOpened) {
        SFileCloseArchive(archive);
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "File was not found in the MPQ archive");
        return nullptr;
    }

    uint64_t size = 0;
    if (!ReadFileSize(file, &size)) {
        SFileCloseFile(file);
        SFileCloseArchive(archive);
        ThrowJavaException(env, "java/lang/IllegalStateException", "Could not read MPQ file size");
        return nullptr;
    }
    if (size > static_cast<uint64_t>(maxBytes) || size > static_cast<uint64_t>(INT32_MAX)) {
        SFileCloseFile(file);
        SFileCloseArchive(archive);
        ThrowJavaException(env, "java/lang/IllegalArgumentException", "File is too large for text preview");
        return nullptr;
    }

    std::vector<uint8_t> bytes;
    try {
        bytes.resize(static_cast<size_t>(size));
    } catch (const std::bad_alloc &) {
        SFileCloseFile(file);
        SFileCloseArchive(archive);
        ThrowJavaException(env, "java/lang/OutOfMemoryError", "Not enough memory to preview MPQ file");
        return nullptr;
    }

    if (size > 0) {
        DWORD bytesRead = 0;
        if (!SFileReadFile(file, bytes.data(), static_cast<DWORD>(size), &bytesRead, nullptr)
            || bytesRead != static_cast<DWORD>(size)) {
            SFileCloseFile(file);
            SFileCloseArchive(archive);
            ThrowJavaException(env, "java/lang/IllegalStateException", "Could not read MPQ file contents");
            return nullptr;
        }
    }
    SFileCloseFile(file);
    SFileCloseArchive(archive);

    jbyteArray result = env->NewByteArray(static_cast<jsize>(bytes.size()));
    if (result == nullptr)
        return nullptr;
    if (!bytes.empty()) {
        env->SetByteArrayRegion(result, 0, static_cast<jsize>(bytes.size()),
            reinterpret_cast<const jbyte *>(bytes.data()));
    }
    return result;
}
