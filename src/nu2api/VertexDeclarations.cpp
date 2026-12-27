#include "legoapi/items/collect/bolts.h"
#include "nu2api/PCInput.h"
#include "nu2api/VertexDeclarations.h"
#include "nu2api/nu3d/nuvertexformat.h"
#include "nu2api/nustencilshadows_PC.h"
#include "nu2api/nuwin32/d3dCore.h"
#include "nu2api/nucore/nuvuvec.h"

extern "C" i32 NuShaderManagerGenGetHardwareVertexProcessing(void) {
    return PCDeviceHardwareVertexProcessingPC;
}

static void PCVertexElementFill(PC_VERTEX_ELEMENT *element, u16 stream, u16 offset, u8 type, u8 method, u8 usage, u8 usage_index) {
    element->stream = stream;
    element->offset = offset;
    element->type = type;
    element->method = method;
    element->usage = usage;
    element->usage_index = usage_index;
}

inline PC_VERTEX_DECL_ENTRY::PC_VERTEX_DECL_ENTRY() {
}

inline PC_VERTEX_DECL_ENTRY::PC_VERTEX_DECL_ENTRY(const u32 &new_key, PC_TEXTURE_RESOURCE *const &new_resource)
    : key(new_key), resource(new_resource) {
}

inline bool PC_VERTEX_DECL_ENTRY::operator<(const PC_VERTEX_DECL_ENTRY &other) const {
    return key < other.key;
}

inline bool PC_VERTEX_DECL_ENTRY::operator>(const PC_VERTEX_DECL_ENTRY &other) const {
    return key > other.key;
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
extern "C" f32 PCShaderShininessFactorStorage = 1.0f;

extern "C" {
    PC_VERTEX_DECL_ENTRY *PCVertexDeclarationFindSlot(const PC_VERTEX_DECL_ENTRY *key, PC_VERTEX_DECL_ENTRY *first, i32 count, u8 *found) {
        PC_VERTEX_DECL_ENTRY *last = first + count - 1;
        PC_VERTEX_DECL_ENTRY *middle;
        while (first <= last) {
            middle = first + (last - first) / 2;
            if (*middle < *key) {
                first = middle + 1;
            } else if (*middle > *key) {
                last = middle - 1;
            } else {
                *found = 1;
                return middle;
            }
        }
        *found = 0;
        return first;
    }
}

extern "C" {
    i32 PCVertexDeclarationCountPC = 0;
    PC_VERTEX_DECL_ENTRY PCVertexDeclarationCachePC[256];

    PC_TEXTURE_RESOURCE *NuGetVertexDeclaration(u32 descriptor) {
        PC_VERTEX_DECL_ENTRY *record;
        i32 count = PCVertexDeclarationCountPC;
        u8 found = 0;
        PC_VERTEX_DECL_ENTRY key(descriptor, NULL);
        record = PCVertexDeclarationFindSlot(&key, PCVertexDeclarationCachePC, count, &found);
        if (!found) {
            PC_VERTEX_ELEMENT elements[24];
            i32 normal;
            i32 tangent;
            i32 binormal;
            i32 diffuse;
            i32 specular;
            i32 texture_mode;
            i32 half_texture_mode;
            i32 weights;
            i32 colour2;
            i32 skinned;
            i32 instanced;
            i32 element_count;
            i32 offset;
            PCByteCopy(record + 1, record, (count - (record - PCVertexDeclarationCachePC)) * sizeof(*record));
            ++PCVertexDeclarationCountPC;
            if ((descriptor & 8) != 0 || (descriptor & 0x880000) != 0) {
                normal = 2;
            } else {
                normal = (descriptor >> 2) & 1;
            }
            if ((descriptor & 0x20) != 0 || (descriptor & 0x1000000) != 0) {
                tangent = 2;
            } else {
                tangent = (descriptor >> 4) & 1;
            }
            if ((descriptor & 0x80) != 0 || (descriptor & 0x2000000) != 0) {
                binormal = 2;
            } else {
                binormal = (descriptor >> 6) & 1;
            }
            diffuse = (descriptor >> 8) & 1;
            specular = (descriptor & 0x600) != 0;
            if ((descriptor >> 27) & 1) {
                texture_mode = 0;
            } else {
                texture_mode = (descriptor >> 11) & 7;
            }
            if ((descriptor >> 27) & 1) {
                half_texture_mode = (descriptor >> 11) & 7;
            } else {
                half_texture_mode = 0;
            }
            weights = (descriptor & 0x8000) ? 2 : (descriptor >> 14) & 1;
            colour2 = (descriptor & 0x20000) ? 2 : (descriptor >> 16) & 1;
            instanced = (descriptor >> 22) & 1;
            skinned = (descriptor >> 26) & 1;
            offset = 0;
            element_count = 0;
            PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0);
            offset += 12;
            switch (normal) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_NORMAL, 0);
                    offset += 12;
                    break;
                case 2:
                    if (PCDeviceHardwareVertexProcessingPC > 1) {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4N, 0, D3DDECLUSAGE_NORMAL, 0);
                    } else {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_NORMAL, 0);
                    }
                    offset += 4;
                    break;
            }
            switch (tangent) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_TANGENT, 0);
                    offset += 12;
                    break;
                case 2:
                    if (PCDeviceHardwareVertexProcessingPC > 1) {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4N, 0, D3DDECLUSAGE_TANGENT, 0);
                    } else {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_TANGENT, 0);
                    }
                    offset += 4;
                    break;
            }
            switch (binormal) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_TANGENT, 1);
                    offset += 12;
                    break;
                case 2:
                    if (PCDeviceHardwareVertexProcessingPC > 1) {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4N, 0, D3DDECLUSAGE_TANGENT, 1);
                    } else {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_TANGENT, 1);
                    }
                    offset += 4;
                    break;
            }
            if (diffuse) {
                PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0);
                offset += 4;
            }
            if (specular) {
                PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 1);
                offset += 4;
            }
            switch (texture_mode) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 8;
                    break;
                case 2:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 16;
                    break;
                case 3:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 16;
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_TEXCOORD, 1);
                    offset += 8;
                    break;
                case 4:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 16;
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT4, 0, D3DDECLUSAGE_TEXCOORD, 1);
                    offset += 16;
                    break;
            }
            switch (half_texture_mode) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_2, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 4;
                    break;
                case 2:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 8;
                    break;
                case 3:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 8;
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_2, 0, D3DDECLUSAGE_TEXCOORD, 1);
                    offset += 4;
                    break;
                case 4:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_4, 0, D3DDECLUSAGE_TEXCOORD, 0);
                    offset += 8;
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT16_4, 0, D3DDECLUSAGE_TEXCOORD, 1);
                    offset += 8;
                    break;
            }
            switch (weights) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_BLENDWEIGHT, 0);
                    offset += 8;
                    break;
                case 2:
                    if (PCDeviceHardwareVertexProcessingPC > 1) {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4N, 0, D3DDECLUSAGE_BLENDWEIGHT, 0);
                    } else {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_BLENDWEIGHT, 0);
                    }
                    offset += 4;
                    break;
            }
            switch (colour2) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_BLENDINDICES, 0);
                    offset += 12;
                    break;
                case 2:
                    if (PCDeviceHardwareVertexProcessingPC > 1) {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4, 0, D3DDECLUSAGE_BLENDINDICES, 0);
                    } else {
                        PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_BLENDINDICES, 0);
                    }
                    offset += 4;
                    break;
            }
            if (skinned) {
                if (PCDeviceHardwareVertexProcessingPC > 1) {
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_UBYTE4N, 0, D3DDECLUSAGE_TEXCOORD, 6);
                } else {
                    PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_TEXCOORD, 6);
                }
                offset += 4;
                PCVertexElementFill(&elements[element_count++], 0, offset, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_TEXCOORD, 7);
                offset += 0;
            }
            switch (instanced) {
                case 1:
                    PCVertexElementFill(&elements[element_count++], 1, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 1);
                    break;
            }
            PC_VERTEX_ELEMENT *end = &elements[element_count];
            end->stream = 0xff;
            end->offset = 0;
            end->type = D3DDECLTYPE_UNUSED;
            end->method = 0;
            end->usage = 0;
            end->usage_index = 0;
            record->key = descriptor;
            PCDeviceCreateVertexDeclaration(elements, &record->resource);
        }
        return record->resource;
    }
}
