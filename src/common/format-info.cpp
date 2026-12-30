/*
* Copyright (c) 2021, NVIDIA CORPORATION. All rights reserved.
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

#include <nvrhi/nvrhi.h>

namespace nvrhi
{
    // Format mapping table. The rows must be in the exactly same order as Format enum members are defined.
    static const FormatInfo c_FormatInfo[] = {
    //        format                   name             bytes blk         kind               red   green   blue  alpha  depth  stencl signed  srgb
        { Format_UNKNOWN,           "UNKNOWN",           0,   0, FormatKind_Integer,      false, false, false, false, false, false, false, false },
        { Format_R8_UINT,           "R8_UINT",           1,   1, FormatKind_Integer,      true,  false, false, false, false, false, false, false },
        { Format_R8_SINT,           "R8_SINT",           1,   1, FormatKind_Integer,      true,  false, false, false, false, false, true,  false },
        { Format_R8_UNORM,          "R8_UNORM",          1,   1, FormatKind_Normalized,   true,  false, false, false, false, false, false, false },
        { Format_R8_SNORM,          "R8_SNORM",          1,   1, FormatKind_Normalized,   true,  false, false, false, false, false, true,  false },
        { Format_RG8_UINT,          "RG8_UINT",          2,   1, FormatKind_Integer,      true,  true,  false, false, false, false, false, false },
        { Format_RG8_SINT,          "RG8_SINT",          2,   1, FormatKind_Integer,      true,  true,  false, false, false, false, true,  false },
        { Format_RG8_UNORM,         "RG8_UNORM",         2,   1, FormatKind_Normalized,   true,  true,  false, false, false, false, false, false },
        { Format_RG8_SNORM,         "RG8_SNORM",         2,   1, FormatKind_Normalized,   true,  true,  false, false, false, false, true,  false },
        { Format_R16_UINT,          "R16_UINT",          2,   1, FormatKind_Integer,      true,  false, false, false, false, false, false, false },
        { Format_R16_SINT,          "R16_SINT",          2,   1, FormatKind_Integer,      true,  false, false, false, false, false, true,  false },
        { Format_R16_UNORM,         "R16_UNORM",         2,   1, FormatKind_Normalized,   true,  false, false, false, false, false, false, false },
        { Format_R16_SNORM,         "R16_SNORM",         2,   1, FormatKind_Normalized,   true,  false, false, false, false, false, true,  false },
        { Format_R16_FLOAT,         "R16_FLOAT",         2,   1, FormatKind_Float,        true,  false, false, false, false, false, true,  false },
        { Format_BGRA4_UNORM,       "BGRA4_UNORM",       2,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_B5G6R5_UNORM,      "B5G6R5_UNORM",      2,   1, FormatKind_Normalized,   true,  true,  true,  false, false, false, false, false },
        { Format_B5G5R5A1_UNORM,    "B5G5R5A1_UNORM",    2,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA8_UINT,        "RGBA8_UINT",        4,   1, FormatKind_Integer,      true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA8_SINT,        "RGBA8_SINT",        4,   1, FormatKind_Integer,      true,  true,  true,  true,  false, false, true,  false },
        { Format_RGBA8_UNORM,       "RGBA8_UNORM",       4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA8_SNORM,       "RGBA8_SNORM",       4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, true,  false },
        { Format_BGRA8_UNORM,       "BGRA8_UNORM",       4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_BGRX8_UNORM,       "BGRX8_UNORM",       4,   1, FormatKind_Normalized,   true,  true,  true,  false, false, false, false, false },
        { Format_SRGBA8_UNORM,      "SRGBA8_UNORM",      4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
        { Format_SBGRA8_UNORM,      "SBGRA8_UNORM",      4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
        { Format_SBGRX8_UNORM,      "SBGRX8_UNORM",      4,   1, FormatKind_Normalized,   true,  true,  true,  false, false, false, false, true  },
        { Format_R10G10B10A2_UNORM, "R10G10B10A2_UNORM", 4,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_R11G11B10_FLOAT,   "R11G11B10_FLOAT",   4,   1, FormatKind_Float,        true,  true,  true,  false, false, false, false, false },
        { Format_RG16_UINT,         "RG16_UINT",         4,   1, FormatKind_Integer,      true,  true,  false, false, false, false, false, false },
        { Format_RG16_SINT,         "RG16_SINT",         4,   1, FormatKind_Integer,      true,  true,  false, false, false, false, true,  false },
        { Format_RG16_UNORM,        "RG16_UNORM",        4,   1, FormatKind_Normalized,   true,  true,  false, false, false, false, false, false },
        { Format_RG16_SNORM,        "RG16_SNORM",        4,   1, FormatKind_Normalized,   true,  true,  false, false, false, false, true,  false },
        { Format_RG16_FLOAT,        "RG16_FLOAT",        4,   1, FormatKind_Float,        true,  true,  false, false, false, false, true,  false },
        { Format_R32_UINT,          "R32_UINT",          4,   1, FormatKind_Integer,      true,  false, false, false, false, false, false, false },
        { Format_R32_SINT,          "R32_SINT",          4,   1, FormatKind_Integer,      true,  false, false, false, false, false, true,  false },
        { Format_R32_FLOAT,         "R32_FLOAT",         4,   1, FormatKind_Float,        true,  false, false, false, false, false, true,  false },
        { Format_RGBA16_UINT,       "RGBA16_UINT",       8,   1, FormatKind_Integer,      true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA16_SINT,       "RGBA16_SINT",       8,   1, FormatKind_Integer,      true,  true,  true,  true,  false, false, true,  false },
        { Format_RGBA16_FLOAT,      "RGBA16_FLOAT",      8,   1, FormatKind_Float,        true,  true,  true,  true,  false, false, true,  false },
        { Format_RGBA16_UNORM,      "RGBA16_UNORM",      8,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA16_SNORM,      "RGBA16_SNORM",      8,   1, FormatKind_Normalized,   true,  true,  true,  true,  false, false, true,  false },
        { Format_RG32_UINT,         "RG32_UINT",         8,   1, FormatKind_Integer,      true,  true,  false, false, false, false, false, false },
        { Format_RG32_SINT,         "RG32_SINT",         8,   1, FormatKind_Integer,      true,  true,  false, false, false, false, true,  false },
        { Format_RG32_FLOAT,        "RG32_FLOAT",        8,   1, FormatKind_Float,        true,  true,  false, false, false, false, true,  false },
        { Format_RGB32_UINT,        "RGB32_UINT",        12,  1, FormatKind_Integer,      true,  true,  true,  false, false, false, false, false },
        { Format_RGB32_SINT,        "RGB32_SINT",        12,  1, FormatKind_Integer,      true,  true,  true,  false, false, false, true,  false },
        { Format_RGB32_FLOAT,       "RGB32_FLOAT",       12,  1, FormatKind_Float,        true,  true,  true,  false, false, false, true,  false },
        { Format_RGBA32_UINT,       "RGBA32_UINT",       16,  1, FormatKind_Integer,      true,  true,  true,  true,  false, false, false, false },
        { Format_RGBA32_SINT,       "RGBA32_SINT",       16,  1, FormatKind_Integer,      true,  true,  true,  true,  false, false, true,  false },
        { Format_RGBA32_FLOAT,      "RGBA32_FLOAT",      16,  1, FormatKind_Float,        true,  true,  true,  true,  false, false, true,  false },
        { Format_D16,               "D16",               2,   1, FormatKind_DepthStencil, false, false, false, false, true,  false, false, false },
        { Format_D24S8,             "D24S8",             4,   1, FormatKind_DepthStencil, false, false, false, false, true,  true,  false, false },
        { Format_X24G8_UINT,        "X24G8_UINT",        4,   1, FormatKind_Integer,      false, false, false, false, false, true,  false, false },
        { Format_D32,               "D32",               4,   1, FormatKind_DepthStencil, false, false, false, false, true,  false, false, false },
        { Format_D32S8,             "D32S8",             8,   1, FormatKind_DepthStencil, false, false, false, false, true,  true,  false, false },
        { Format_X32G8_UINT,        "X32G8_UINT",        8,   1, FormatKind_Integer,      false, false, false, false, false, true,  false, false },
        { Format_BC1_UNORM,         "BC1_UNORM",         8,   4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_BC1_UNORM_SRGB,    "BC1_UNORM_SRGB",    8,   4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
        { Format_BC2_UNORM,         "BC2_UNORM",         16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_BC2_UNORM_SRGB,    "BC2_UNORM_SRGB",    16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
        { Format_BC3_UNORM,         "BC3_UNORM",         16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_BC3_UNORM_SRGB,    "BC3_UNORM_SRGB",    16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
        { Format_BC4_UNORM,         "BC4_UNORM",         8,   4, FormatKind_Normalized,   true,  false, false, false, false, false, false, false },
        { Format_BC4_SNORM,         "BC4_SNORM",         8,   4, FormatKind_Normalized,   true,  false, false, false, false, false, true,  false },
        { Format_BC5_UNORM,         "BC5_UNORM",         16,  4, FormatKind_Normalized,   true,  true,  false, false, false, false, false, false },
        { Format_BC5_SNORM,         "BC5_SNORM",         16,  4, FormatKind_Normalized,   true,  true,  false, false, false, false, true,  false },
        { Format_BC6H_UFLOAT,       "BC6H_UFLOAT",       16,  4, FormatKind_Float,        true,  true,  true,  false, false, false, false, false },
        { Format_BC6H_SFLOAT,       "BC6H_SFLOAT",       16,  4, FormatKind_Float,        true,  true,  true,  false, false, false, true,  false },
        { Format_BC7_UNORM,         "BC7_UNORM",         16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, false },
        { Format_BC7_UNORM_SRGB,    "BC7_UNORM_SRGB",    16,  4, FormatKind_Normalized,   true,  true,  true,  true,  false, false, false, true  },
    };

    const FormatInfo& getFormatInfo(Format format)
    {
        static_assert(sizeof(c_FormatInfo) / sizeof(FormatInfo) == size_t(Format_COUNT), 
            "The format info table doesn't have the right number of elements");

        if (uint32(format) >= uint32(Format_COUNT))
            return c_FormatInfo[0]; // UNKNOWN

        const FormatInfo& info = c_FormatInfo[uint32(format)];
        ASSERT(info.format == format);
        return info;
    }

} // namespace nvrhi::d3d11
