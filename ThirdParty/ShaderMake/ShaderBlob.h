/*
* Copyright (c) 2014-2021, NVIDIA CORPORATION. All rights reserved.
*
* Permission is hereby granted, free of charge, to any person obtaining a
* copy of this software and associated documentation files (the "Software"),
* to deal in the Software without restriction, including without limitation
* the rights to use, copy, modify, merge, publish, distribute, sublicense,
* and/or sell copies of the Software, and to permit persons to whom the
* Software is furnished to do so, subject to the following conditions:
*
* The above copyright notice and this permission notice shall be included in
* all copies or substantial portions of the Software.
*
* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
* IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
* FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
* THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
* LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
* FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
* DEALINGS IN THE SOFTWARE.
*/

#pragma once

#include "nvrhi/common/core.h"

namespace ShaderMake
{

struct ShaderConstant
{
    const char* name;
    const char* value;
};

struct ShaderBlobEntry
{
    uint32 permutationSize;
    uint32 dataSize;
};

bool FindPermutationInBlob(
    const void* blob,
    size_t blobSize,
    const ShaderConstant* constants,
    uint32 numConstants,
    const void** pBinary,
    size_t* pSize
);

// the keys point into the blob
Slice<StringView> EnumeratePermutationsInBlob(
    Arena* arena,
    const void* blob,
    size_t blobSize
);

StringView FormatShaderNotFoundMessage(
    Arena* arena,
    const void* blob,
    size_t blobSize,
    const ShaderConstant* constants,
    uint32 numConstants
);

typedef bool (*WriteFileCallback)(const void* data, size_t size, void* context);

bool WriteFileHeader(
	WriteFileCallback write,
    void* context
);

bool WritePermutation(
	WriteFileCallback write,
    void* context,
	StringView permutationKey,
	const void* binary,
	size_t binarySize
);

} // namespace ShaderMake

#ifdef NVRHI_IMPLEMENTATION

namespace ShaderMake
{

static const char* g_BlobSignature = "NVSP";
static size_t g_BlobSignatureSize = 4;

bool FindPermutationInBlob(const void* blob, size_t blobSize, const ShaderConstant* constants, uint32 numConstants, const void** pBinary, size_t* pSize)
{
    if (!blob || blobSize < g_BlobSignatureSize)
        return false;

    if (!pBinary || !pSize)
        return false;

    if (memcmp(blob, g_BlobSignature, g_BlobSignatureSize) != 0)
    {
        if (numConstants == 0)
        {
            *pBinary = blob;
            *pSize = blobSize;

            return true; // this blob is not a permutation blob, and no permutation is requested
        }
        else
            return false; // this blob is not a permutation blob, but the caller requested a permutation
    }

    blob = static_cast<const char*>(blob) + g_BlobSignatureSize;
    blobSize -= g_BlobSignatureSize;

    ArenaScope scratch(ScratchBegin());
    StringView permutation = "";
    for (uint32 n = 0; n < numConstants; n++)
    {
        const char* separator = n + 1 < numConstants ? " " : "";
        permutation = PushFormat(scratch, "%.*s%s=%s%s", int(permutation.size()), permutation.data(), constants[n].name, constants[n].value, separator);
    }

    while (blobSize > sizeof(ShaderBlobEntry))
    {
        const ShaderBlobEntry* header = static_cast<const ShaderBlobEntry*>(blob);

        if (header->dataSize == 0)
            return false; // last header in the blob is empty

        if (blobSize < sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize)
            return false; // insufficient bytes in the blob, cannot continue

        const char* entryPermutation = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry);

        if ((header->permutationSize == permutation.size()) && ((permutation.size() == 0) || (memcmp(entryPermutation, permutation.data(), permutation.size()) == 0)))
        {
            const char* binary = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry) + header->permutationSize;

            *pBinary = binary;
            *pSize = header->dataSize;

            return true;
        }

        size_t offset = sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize;
        blob = static_cast<const char*>(blob) + offset;
        blobSize -= offset;
    }

    return false; // went through the blob, permutation not found
}

Slice<StringView> EnumeratePermutationsInBlob(Arena* arena, const void* blob, size_t blobSize)
{
    if (!blob || blobSize < g_BlobSignatureSize)
        return {};

    if (memcmp(blob, g_BlobSignature, g_BlobSignatureSize) != 0)
        return {};

    blob = static_cast<const char*>(blob) + g_BlobSignatureSize;
    blobSize -= g_BlobSignatureSize;

    ArenaScope scratch(ScratchBegin(arena));
    ChunkList<StringView> permutations = {};

    while (blobSize > sizeof(ShaderBlobEntry))
    {
        const ShaderBlobEntry* header = static_cast<const ShaderBlobEntry*>(blob);

        if (header->dataSize == 0)
            break;

        if (blobSize < sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize)
            break;

        const char* key = static_cast<const char*>(blob) + sizeof(ShaderBlobEntry);
        const StringView permutation = header->permutationSize > 0 ? StringView(key, header->permutationSize) : StringView("<default>");
        ChunkListPush(scratch, permutations, permutation);

        size_t offset = sizeof(ShaderBlobEntry) + header->dataSize + header->permutationSize;
        blob = static_cast<const char*>(blob) + offset;
        blobSize -= offset;
    }

    return PushSliceFromList(arena, permutations);
}

StringView FormatShaderNotFoundMessage(Arena* arena, const void* blob, size_t blobSize, const ShaderConstant* constants, uint32 numConstants)
{
    ArenaScope scratch(ScratchBegin(arena));
    ArenaArray<char> message;
    ArenaArrayInit(message, "shaderMessage");

    auto Append = [&message](StringView text) { ArenaArrayAppend(message, text.data(), text.size()); };

    Append("Couldn't find the required shader permutation in the blob, or the blob is corrupted.\n");
    Append("Required permutation key: \n");

    if (numConstants)
    {
        for (uint32 n = 0; n < numConstants; n++)
        {
            Append(constants[n].name);
            Append("=");
            Append(constants[n].value);
            Append(";");
        }
    }
    else
        Append("<default>");

    Append("\n");

    const Slice<StringView> permutations = EnumeratePermutationsInBlob(scratch, blob, blobSize);

    if (permutations.count)
    {
        Append("Permutations available in the blob:\n");
        for (StringView key : permutations)
        {
            Append(key);
            Append("\n");
        }
    }
    else
        Append("No permutations found in the blob.");

    const StringView result = PushString(arena, StringView(message.data, message.count));
    ArenaArrayRelease(message);
    return result;
}

bool WriteFileHeader(
    WriteFileCallback write,
    void* context)
{
    return write(g_BlobSignature, g_BlobSignatureSize, context);
}

bool WritePermutation(
    WriteFileCallback write,
    void* context,
    StringView permutationKey,
    const void* binary,
    size_t binarySize)
{
    ShaderBlobEntry binaryEntry{};
    binaryEntry.permutationSize = (uint32)permutationKey.size();
    binaryEntry.dataSize = (uint32)binarySize;

    bool success;
    success = write(&binaryEntry, sizeof(binaryEntry), context);
    success &= write(permutationKey.data(), binaryEntry.permutationSize, context);
    success &= write(binary, binarySize, context);
    return success;
}

} // namespace ShaderMake

#endif