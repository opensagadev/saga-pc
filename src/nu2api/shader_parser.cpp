#define SAGA_SHADER_PARSER_TYPES
#include "gamelib/util/CRC16.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/nufile/nufile.h"
#include "nu2api/shader_parser.h"
#include <string.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include "nu2api/nucore/nuvuvec.h"

inline ShaderParserInclude::~ShaderParserInclude() {
    SafeDeleteArray(name);
}

void ShaderCompilerParser::LoadSourceLines(ShaderCompilerBufferAllocator *input, i32 offset) {
    char line_memory[512];
    VirtualStackAllocator memory(line_memory, sizeof(line_memory));
    ShaderCompilerBufferAllocator line(memory, sizeof(line_memory));
    while (ReadLine(input, &offset, &line)) {
        i32 cursor = 0;
        if (ShaderLineIsDirective(&line, &cursor)) {
            ++cursor;
            ProcessDirective(&line, &cursor);
        } else if (emit_text != 0) {
            AppendTextLine(line);
        }
        line.length = 0;
    }
}

ShaderCompilerParser::ShaderCompilerParser() : text(0x1000, true) {
    include_directories[0] = 0;
    head = NULL;
    tail = NULL;
    emit_text = 0;
    arena = NULL;
    memset(branches, 0, sizeof(branches));
    branch_count = 0;
    memset(scopes, 0, sizeof(scopes));
    scope_count = 0;
}

ShaderCompilerParser::~ShaderCompilerParser() {
    ClearIncludes();
}

ShaderCompilerBufferAllocator *ShaderCompilerParser::LoadInclude(const char *name) {
    for (std::vector<ShaderParserInclude *>::iterator i = includes.begin(); i < includes.end(); i++) {
        ShaderParserInclude *include = *i;
        if (strcmp(include->name, name) == 0) {
            return &include->buffer;
        }
    }
    char directory[256];
    char path[256];
    NUFILE file = 0;
    i32 cursor = 0;

    bool more = NextIncludeDirectory(include_directories, &cursor, directory);
    while (more) {
        if (file != 0) {
            break;
        }
        sprintf(path, "%s\\%s", directory, name);
        file = NuFileOpen(path, 0);
        more = NextIncludeDirectory(include_directories, &cursor, directory);
    }
    i32 size = (i32)NuFileOpenSize(file);
    if (size <= 0) {
        return NULL;
    }
    ShaderParserInclude *include = new ShaderParserInclude(_strdup(name), size);
    ShaderCompilerBufferAllocator *buffer = &include->buffer;
    if (buffer->capacity < size) {
        buffer->Resize(size);
    }
    buffer->length = size;
    includes.push_back(include);
    NuFileRead(file, buffer->data, include->buffer.length);
    NuFileClose(file);
    return buffer;
}

void ShaderCompilerParser::ParseDeclaration(ShaderCompilerBufferAllocator *input, i32 *cursor) {
    char temporary[200];
    VirtualStackAllocator memory(temporary, sizeof(temporary));
    u32 flags = 1;
    i32 count = -1;
    i32 vertex = -1;
    i32 depth = 0;
    char *name = NULL;
    char *custom = NULL;
    i32 pixel = -1;
    i32 semantic = SHADER_SEMANTIC_DEFAULT;
    i32 state = SHADER_PARSE_KEYWORD;
    i32 type = 0;
    u8 shared = 0;
    ShaderLexicalSlice token(NULL, 0);
    u8 show;
    bool uniform;
    while (state != SHADER_PARSE_DONE && lexer.Next(input, cursor, &token)) {
        switch (state) {
            case SHADER_PARSE_KEYWORD:
                if (token.Equals("nu2_use")) {
                    state = SHADER_PARSE_USE_OPEN;
                } else if (token.Equals("nu2_declare")) {
                    state = SHADER_PARSE_DECLARE_OPEN;
                } else if (token.Equals("nu2_anchorPoint")) {
                    state = SHADER_PARSE_ANCHOR_OPEN;
                } else if (token.Equals("nu2_showDefine")) {
                    state = SHADER_PARSE_SHOW_DEFINE_VALUE;
                } else {
                    if (token.Equals("nu2_debug")) {
                        ParseDebug(input, cursor);
                    }
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_SHOW_DEFINE_VALUE:
                if (token.Equals("true")) {
                    show = 1;
                } else if (token.Equals("false")) {
                    show = 0;
                }
                SetShowDefinitions(show);
                state = SHADER_PARSE_DONE;
                break;
            case SHADER_PARSE_USE_OPEN:
                if (token.Equals("(")) {
                    state = SHADER_PARSE_USE_STORAGE;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_USE_STORAGE:
                if (token.Equals("vs_local")) {
                    flags = SHADER_DECL_VS_LOCAL | SHADER_DECL_VERTEX;
                } else if (token.Equals("fs_local")) {
                    flags = SHADER_DECL_FS_LOCAL | SHADER_DECL_PIXEL;
                } else if (token.Equals("varying")) {
                    flags = SHADER_DECL_VARYING | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                } else if (token.Equals("attribute")) {
                    flags = SHADER_DECL_ATTRIBUTE | SHADER_DECL_VERTEX;
                } else if (token.Equals("uniform")) {
                    flags = SHADER_DECL_UNIFORM | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                } else {
                    state = SHADER_PARSE_DONE;
                    break;
                }
                state = SHADER_PARSE_USE_COMMA;
                break;
            case SHADER_PARSE_USE_COMMA:
                token.Equals(",");
                state = SHADER_PARSE_USE_NAME;
                break;
            case SHADER_PARSE_USE_NAME:
                if (token.Equals("*")) {
                    ++depth;
                } else {
                    name = token.ArenaCopy(&memory);
                    state = SHADER_PARSE_USE_CLOSE;
                }
                break;
            case SHADER_PARSE_USE_CLOSE:
                if (token.Equals(")")) {
                    UseDeclaration(flags, depth, name);
                }
                state = SHADER_PARSE_DONE;
                break;
            case SHADER_PARSE_DECLARE_OPEN:
                token.Equals("(");
                state = SHADER_PARSE_DECLARE_STORAGE;
                break;
            case SHADER_PARSE_DECLARE_STORAGE:
                if (token.Equals("vs_local")) {
                    flags = SHADER_DECL_VS_LOCAL | SHADER_DECL_VERTEX;
                    state = SHADER_PARSE_DECLARE_STORAGE_COMMA;
                } else if (token.Equals("fs_local")) {
                    flags = SHADER_DECL_FS_LOCAL | SHADER_DECL_PIXEL;
                    state = SHADER_PARSE_DECLARE_STORAGE_COMMA;
                } else if (token.Equals("varying")) {
                    flags = SHADER_DECL_VARYING | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                    state = SHADER_PARSE_DECLARE_STORAGE_COMMA;
                } else if (token.Equals("attribute")) {
                    flags = SHADER_DECL_ATTRIBUTE | SHADER_DECL_VERTEX;
                    state = SHADER_PARSE_DECLARE_STORAGE_COMMA;
                } else if (token.Equals("uniform")) {
                    flags = SHADER_DECL_UNIFORM | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                    state = SHADER_PARSE_DECLARE_REGISTER;
                } else if (token.Equals("shared")) {
                    state = SHADER_PARSE_DECLARE_SHARED_UNIFORM;
                    shared = 1;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_DECLARE_SHARED_UNIFORM:
                if (token.Equals("uniform")) {
                    flags = SHADER_DECL_UNIFORM | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                    state = SHADER_PARSE_DECLARE_REGISTER;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_DECLARE_REGISTER:
                if (token.Equals(",")) {
                    flags = SHADER_DECL_UNIFORM | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX | (shared ? SHADER_DECL_SHARED : 0);
                    state = SHADER_PARSE_DECLARE_TYPE;
                } else {
                    if (token.StartsWith("vreg")) {
                        vertex = token.AsInteger(4);
                    } else if (token.StartsWith("freg")) {
                        pixel = token.AsInteger(4);
                    }
                    state = SHADER_PARSE_DECLARE_REGISTER2;
                }
                break;
            case SHADER_PARSE_DECLARE_REGISTER2:
                if (token.Equals(",")) {
                    state = SHADER_PARSE_DECLARE_TYPE;
                    flags = ShaderDeclarationFlags(shared, vertex >= 0, pixel >= 0);
                } else {
                    if (token.StartsWith("vreg")) {
                        vertex = token.AsInteger(4);
                    } else if (token.StartsWith("freg")) {
                        pixel = token.AsInteger(4);
                    }
                    state = SHADER_PARSE_DECLARE_STORAGE_COMMA;
                }
                break;
            case SHADER_PARSE_DECLARE_STORAGE_COMMA:
                token.Equals(",");
                uniform = (flags & SHADER_DECL_UNIFORM) != 0;
                if (uniform) {
                    flags = ShaderDeclarationFlags(shared, vertex >= 0, pixel >= 0);
                }
                state = SHADER_PARSE_DECLARE_TYPE;
                break;
            case SHADER_PARSE_DECLARE_TYPE:
                if (token.Equals("1")) {
                    type = SHADER_TYPE_FLOAT;
                } else if (token.Equals("2")) {
                    type = SHADER_TYPE_FLOAT2;
                } else if (token.Equals("3")) {
                    type = SHADER_TYPE_FLOAT3;
                } else if (token.Equals("4")) {
                    type = SHADER_TYPE_FLOAT4;
                } else if (token.Equals("float")) {
                    type = SHADER_TYPE_FLOAT;
                } else if (token.Equals("float1")) {
                    type = SHADER_TYPE_FLOAT1;
                } else if (token.Equals("float2")) {
                    type = SHADER_TYPE_FLOAT2;
                } else if (token.Equals("float3")) {
                    type = SHADER_TYPE_FLOAT3;
                } else if (token.Equals("float4")) {
                    type = SHADER_TYPE_FLOAT4;
                } else if (token.Equals("float3x3")) {
                    type = SHADER_TYPE_FLOAT3X3;
                } else if (token.Equals("float4x4")) {
                    type = SHADER_TYPE_FLOAT4X4;
                } else if (token.Equals("half")) {
                    type = SHADER_TYPE_HALF;
                } else if (token.Equals("half1")) {
                    type = SHADER_TYPE_HALF1;
                } else if (token.Equals("half2")) {
                    type = SHADER_TYPE_HALF2;
                } else if (token.Equals("half3")) {
                    type = SHADER_TYPE_HALF3;
                } else if (token.Equals("half4")) {
                    type = SHADER_TYPE_HALF4;
                } else if (token.Equals("half3x3")) {
                    type = SHADER_TYPE_HALF3X3;
                } else if (token.Equals("half4x4")) {
                    type = SHADER_TYPE_HALF4X4;
                } else if (token.Equals("bool")) {
                    type = SHADER_TYPE_BOOL;
                } else if (token.Equals("hook")) {
                    type = SHADER_TYPE_HOOK;
                } else if (token.Equals("int")) {
                    type = SHADER_TYPE_INT;
                } else if (token.Equals("sampler")) {
                    type = SHADER_TYPE_SAMPLER2D;
                } else if (token.Equals("sampler1D")) {
                    type = SHADER_TYPE_SAMPLER1D;
                } else if (token.Equals("sampler2D")) {
                    type = SHADER_TYPE_SAMPLER2D;
                } else if (token.Equals("sampler3D")) {
                    type = SHADER_TYPE_SAMPLER3D;
                } else if (token.Equals("samplerCUBE")) {
                    type = SHADER_TYPE_SAMPLERCUBE;
                }
                state = type != 0 ? 14 : 26;
                break;
            case SHADER_PARSE_DECLARE_ARRAY:
                if (token.Equals("[")) {
                    state = SHADER_PARSE_DECLARE_ARRAY_COUNT;
                } else if (token.Equals(",")) {
                    state = SHADER_PARSE_DECLARE_NAME;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_DECLARE_ARRAY_COUNT:
                if (token.Equals("]")) {
                    count = -2;
                    state = SHADER_PARSE_DECLARE_ARRAY_COMMA;
                } else {
                    count = token.AsInteger(0);
                    state = SHADER_PARSE_DECLARE_ARRAY_CLOSE;
                }
                break;
            case SHADER_PARSE_DECLARE_ARRAY_CLOSE:
                if (token.Equals("]")) {
                    state = SHADER_PARSE_DECLARE_ARRAY_COMMA;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_DECLARE_ARRAY_COMMA:
                if (token.Equals(",")) {
                    state = SHADER_PARSE_DECLARE_NAME;
                } else {
                    state = SHADER_PARSE_DONE;
                }
                break;
            case SHADER_PARSE_DECLARE_NAME:
                name = token.ArenaCopy(&memory);
                state = SHADER_PARSE_DECLARE_NAME_COMMA;
                break;
            case SHADER_PARSE_DECLARE_NAME_COMMA:
                token.Equals(",");
                state = SHADER_PARSE_DECLARE_SEMANTIC;
                break;
            case SHADER_PARSE_DECLARE_SEMANTIC:
                semantic = ShaderDeclarationSemantic(&token);
                if (semantic == SHADER_SEMANTIC_CUSTOM) {
                    custom = token.ArenaCopy(&memory);
                }
                state = SHADER_PARSE_DECLARE_CLOSE;
                break;
            case SHADER_PARSE_DECLARE_CLOSE:
                if (token.Equals(")")) {
                    AddDeclaration(flags, type, count, name, semantic, custom, vertex, pixel);
                }
                state = SHADER_PARSE_DONE;
                break;
            case SHADER_PARSE_ANCHOR_OPEN:
                token.Equals("(");
                state = SHADER_PARSE_ANCHOR_STORAGE;
                break;
            case SHADER_PARSE_ANCHOR_STORAGE:
                if (token.Equals("uniform")) {
                    flags = SHADER_DECL_UNIFORM | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                } else if (token.Equals("attribute")) {
                    flags = SHADER_DECL_ATTRIBUTE | SHADER_DECL_VERTEX;
                } else if (token.Equals("varying")) {
                    flags = SHADER_DECL_VARYING | SHADER_DECL_PIXEL | SHADER_DECL_VERTEX;
                } else if (token.Equals("vs_local")) {
                    flags = SHADER_DECL_VS_LOCAL | SHADER_DECL_VERTEX;
                } else if (token.Equals("fs_local")) {
                    flags = SHADER_DECL_FS_LOCAL | SHADER_DECL_PIXEL;
                } else {
                    state = SHADER_PARSE_DONE;
                    break;
                }
                state = SHADER_PARSE_ANCHOR_CLOSE;
                break;
            case SHADER_PARSE_ANCHOR_CLOSE:
                if (token.Equals(")")) {
                    EmitDeclarations(flags);
                }
                state = SHADER_PARSE_DONE;
                break;
            default:
                break;
        }
    }
}

ShaderParserNode *ShaderCompilerParser::Parse(ShaderCompilerBufferAllocator *input, i32 offset, u8 emit, VirtualStackAllocator *memory) {
    arena = memory;
    emit_text = emit;
    head = NULL;
    tail = NULL;
    branch_count = 0;
    scope_count = 0;
    LoadSourceLines(input, offset);
    FlushText();
    ShaderParserNode *result = head;
    arena = NULL;
    emit_text = 0;
    return result;
}

void ShaderCompilerParser::DefineMacro(const char *name, const char *value) {
    FlushText();
    char *copy_name;
    copy_name = ShaderCloneArenaString(name, arena);
    char *copy_value;
    if (value != NULL) {
        copy_value = ShaderCloneArenaString(value, arena);
    } else {
        copy_value = NULL;
    }
    ShaderParserMacroNode *node = new (arena) ShaderParserMacroNode(copy_name, copy_value);
    AppendNode(node);
}

void ShaderCompilerParser::UndefineMacro(const char *name) {
    FlushText();
    char *copy;
    copy = ShaderCloneArenaString(name, arena);
    ShaderParserUndefNode *node = new (arena) ShaderParserUndefNode(copy);
    AppendNode(node);
}

void ShaderCompilerParser::BeginIf(ShaderConditionNode *condition) {
    FlushText();
    ShaderParserBranchNode *node = new (arena) ShaderParserBranchNode(condition);
    AppendNode(node);
    branches[branch_count++] = node;
    scopes[scope_count++] = node;
    tail = &node->if_true;
}

void ShaderCompilerParser::BeginElse() {
    FlushText();
    tail = &branches[branch_count - 1]->if_false;
}

void ShaderCompilerParser::BeginElseIf(ShaderConditionNode *condition) {
    FlushText();
    tail = &branches[branch_count - 1]->if_false;
    ShaderParserBranchNode *node = new (arena) ShaderParserBranchNode(condition);
    AppendNode(node);
    branches[branch_count++] = node;
    tail = &node->if_true;
}

void ShaderCompilerParser::EndIf() {
    FlushText();
    while (branches[branch_count - 1] != scopes[scope_count - 1]) {
        --branch_count;
    }
    --branch_count;
    tail = &branches[branch_count]->next;
    --scope_count;
}

void ShaderCompilerParser::SetShowDefinitions(u8 enabled) {
    FlushText();
    ShaderParserToggle *node = new (arena) ShaderParserToggle(enabled);
    AppendNode(node);
}

void ShaderCompilerParser::UseDeclaration(u32 flags, i32 depth, const char *name) {
    FlushText();
    char *copy;
    copy = ShaderCloneArenaString(name, arena);
    ShaderParserReference *node = new (arena) ShaderParserReference(flags, depth, copy);
    AppendNode(node);
}

void ShaderCompilerParser::AddDeclaration(u32 flags, i32 type, i32 count, const char *name, i32 semantic, const char *custom, i32 vertex,
                                          i32 pixel) {
    FlushText();
    char *copy;
    copy = ShaderCloneArenaString(name, arena);
    char *custom_copy;
    if (custom != NULL) {
        custom_copy = ShaderCloneArenaString(custom, arena);
    } else {
        custom_copy = NULL;
    }
    ShaderParserDeclaration *node = new (arena) ShaderParserDeclaration(flags, type, count, copy, semantic, custom_copy, vertex, pixel);
    AppendNode(node);
}

void ShaderCompilerParser::EmitDeclarations(u32 flags) {
    FlushText();
    ShaderParserEmit *node = new (arena) ShaderParserEmit(flags);
    AppendNode(node);
}

ShaderConditionNode *ShaderCompilerParser::ParseExpression(ShaderCompilerBufferAllocator *input, i32 *cursor) {
    ShaderConditionNode *stack[100];
    i32 count = 0;
    ShaderConditionNode *current = NULL;
    ShaderLexicalSlice slice(NULL, 0);
    while (lexer.Next(input, cursor, &slice)) {
        char *token = slice.ArenaCopy(arena);
        ShaderConditionNode *node = new (arena) ShaderConditionNode(token, NULL, NULL);
        if (current == NULL) {
            current = node;
        } else if (strcmp(token, "(") == 0) {
            stack[count++] = current;
            current = current->AppendOperand(node);
        } else if (strcmp(token, ")") == 0) {
            do {
                if (strcmp(current->token, "(") == 0) {
                    break;
                }
                if (count == 0) {
                    current = NULL;
                    break;
                }
                current = stack[--count];
            } while (current != NULL);
            const_cast<char *>(current->token)[0] = '\x80';
        } else if (lexer.IsSpecialToken(token)) {
            if (strcmp(current->token, "(") == 0) {
                stack[count++] = current;
            } else if (lexer.IsSpecialToken(current->token) && ShaderConditionHigherPrecedence(token, current->token)) {
                stack[count++] = current;
                current = current->AppendOperand(node);
            } else {
                bool attached = false;
                while (count != 0) {
                    ShaderConditionNode *parent = stack[count - 1];
                    if (strcmp(parent->token, "(") == 0) {
                        node->left = current;
                        parent->left = node;
                        current = node;
                        attached = true;
                        break;
                    }
                    if (ShaderConditionHigherPrecedence(token, parent->token)) {
                        node->left = current;
                        parent->right = node;
                        current = node;
                        attached = true;
                        break;
                    }
                    current = stack[--count];
                }
                if (!attached) {
                    node->left = current;
                    current = node;
                }
            }
        } else if (strcmp(current->token, "(") == 0 || lexer.IsSpecialToken(current->token)) {
            stack[count++] = current;
            current = current->AppendOperand(node);
        }
    }
    return stack[0];
}

void ShaderCompilerParser::FlushText() {
    i32 count = text.length;
    if (count > 0) {
        char *bytes = reinterpret_cast<char *>(arena->cursor);
        arena->cursor += count;
        memcpy(bytes, text.data, count);
        ShaderParserTextNode *node = new (arena) ShaderParserTextNode(bytes, count);
        AppendNode(node);
        text.length = 0;
    }
}

extern "C" bool ShaderConditionHigherPrecedence(const char *left, const char *right) {
    return ShaderConditionPrecedence(left) > ShaderConditionPrecedence(right);
}

void ShaderCompilerParser::ClearIncludes() {
    for (std::vector<ShaderParserInclude *>::iterator i = includes.begin(); i < includes.end(); i++) {
        delete *i;
    }
    includes.clear();
}

void ShaderCompilerParser::ProcessDirective(ShaderCompilerBufferAllocator *input, i32 *cursor) {
    char temporary[200];
    VirtualStackAllocator memory(temporary, sizeof(temporary));
    char *name = NULL;
    ShaderLexicalSlice token(NULL, 0);
    i32 state = SHADER_DIRECTIVE_KEYWORD;
    while (state != SHADER_DIRECTIVE_DONE && lexer.Next(input, cursor, &token)) {
        switch (state) {
            case SHADER_DIRECTIVE_KEYWORD:
                if (token.Equals("define")) {
                    state = SHADER_DIRECTIVE_DEFINE_NAME;
                } else if (token.Equals("ifdef")) {
                    // Not handled; the following tokens are still scanned.
                } else if (token.Equals("ifndef")) {
                    // Not handled; the following tokens are still scanned.
                } else if (token.Equals("undef")) {
                    state = SHADER_DIRECTIVE_UNDEF_NAME;
                } else if (token.Equals("include")) {
                    state = SHADER_DIRECTIVE_INCLUDE_PATH;
                } else if (token.Equals("pragma")) {
                    ParseDeclaration(input, cursor);
                    state = SHADER_DIRECTIVE_DONE;
                } else if (token.Equals("if")) {
                    BeginIf(ParseExpression(input, cursor));
                    state = SHADER_DIRECTIVE_DONE;
                } else if (token.Equals("else")) {
                    BeginElse();
                    state = SHADER_DIRECTIVE_DONE;
                } else if (token.Equals("elif")) {
                    BeginElseIf(ParseExpression(input, cursor));
                    state = SHADER_DIRECTIVE_DONE;
                } else if (token.Equals("endif")) {
                    EndIf();
                    state = SHADER_DIRECTIVE_DONE;
                } else {
                    state = SHADER_DIRECTIVE_DONE;
                }
                break;
            case SHADER_DIRECTIVE_DEFINE_NAME:
                name = token.ArenaCopy(&memory);
                state = SHADER_DIRECTIVE_DEFINE_VALUE;
                break;
            case SHADER_DIRECTIVE_DEFINE_VALUE:
                DefineMacro(name, token.ArenaCopy(&memory));
                state = SHADER_DIRECTIVE_DONE;
                break;
            case SHADER_DIRECTIVE_UNDEF_NAME:
                UndefineMacro(token.ArenaCopy(&memory));
                state = SHADER_DIRECTIVE_DONE;
                break;
            case SHADER_DIRECTIVE_INCLUDE_PATH: {
                char *path = token.HeapCopy();
                ShaderCompilerBufferAllocator *included = LoadInclude(path + 1);
                if (included != NULL) {
                    LoadSourceLines(included, 0);
                }
                delete path;
                state = SHADER_DIRECTIVE_DONE;
                break;
            }
        }
    }
    if (state == SHADER_DIRECTIVE_DEFINE_VALUE) {
        DefineMacro(name, NULL);
    }
}

void ShaderCompilerBufferAllocator::AppendSlice(const ShaderLexicalSlice &slice) {
    AppendBytes(slice.begin, slice.length);
}

ShaderCompilerBufferAllocator &ShaderCompilerBufferAllocator::operator<<(const ShaderLexicalSlice &slice) {
    AppendBytes(slice.begin, slice.length);
    return *this;
}

extern "C" u32 ShaderDeclarationFlags(u8 shared, u8 vertex, u8 pixel) {
    return (shared ? 0x4000u : 0u) | (vertex ? 0x2000u : 0u) | (pixel ? 0x1000u : 0u) | 0x20u;
}

inline i32 ShaderLexicalReader::IsSpecialToken(const char *token) {
    return (ShaderLexicalClasses[(u8)token[0]] & SHADER_CHAR_OPERATOR) != 0 || strcmp(token, "defined") == 0;
}

inline ShaderLexicalSlice::ShaderLexicalSlice(const char *text, i32 size) : begin(text), length(size) {
}

bool ShaderLexicalSlice::NotEquals(const char *text) {
    return !Equals(text);
}

inline ShaderConditionNode::ShaderConditionNode(const char *token, ShaderConditionNode *left, ShaderConditionNode *right)
    : left(left), right(right), token(token) {
}

inline ShaderConditionNode *ShaderConditionNode::AppendOperand(ShaderConditionNode *operand) {
    if (left != NULL) {
        if (right != NULL) {
            return NULL;
        }
        right = operand;
        return operand;
    }
    left = operand;
    return operand;
}

inline ShaderParserNode::ShaderParserNode(i32 kind) : kind(kind), next(NULL) {
}

inline ShaderParserBranchNode::ShaderParserBranchNode(ShaderConditionNode *condition)
    : ShaderParserNode(0), if_true(NULL), if_false(NULL), condition(condition) {
}

inline ShaderParserMacroNode::ShaderParserMacroNode(char *name, char *value) : ShaderParserNode(1), name(name), value(value) {
}

inline ShaderParserUndefNode::ShaderParserUndefNode(char *name) : ShaderParserNode(2), name(name) {
}

inline ShaderParserDeclaration::ShaderParserDeclaration(u32 flags, i32 type, i32 array_count, char *name, i32 semantic,
                                                        char *custom_semantic, i32 vertex_register, i32 pixel_register)
    : ShaderParserNode(3), flags(flags), type(type), array_count(array_count), name(name), semantic(semantic),
      custom_semantic(custom_semantic), vertex_register(vertex_register), pixel_register(pixel_register) {
}

inline ShaderParserReference::ShaderParserReference(u32 flags, i32 alias_depth, char *name)
    : ShaderParserNode(4), flags(flags), alias_depth(alias_depth), name(name) {
}

inline ShaderParserEmit::ShaderParserEmit(u32 flags) : ShaderParserNode(6), flags(flags) {
}

inline ShaderParserToggle::ShaderParserToggle(u8 enabled) : ShaderParserNode(5), enabled(enabled) {
}

inline ShaderParserTextNode::ShaderParserTextNode(char *bytes, i32 count) : ShaderParserNode(7), bytes(bytes), count(count) {
}

inline ShaderParserInclude::ShaderParserInclude(const char *name, i32 size) : name(name), buffer(size, true) {
}

void ShaderCompilerParser::SetIncludeDirectories(const char *paths) {
    strcpy(include_directories, paths);
}

inline bool ShaderCompilerParser::ReadLine(const ShaderCompilerBufferAllocator *text, i32 *position, ShaderCompilerBufferAllocator *line) {
    if (*position >= text->length) {
        return false;
    }
    const char *c = text->data + *position;
    const char *end = text->data + text->length;
    i32 count = 0;
    while (c < end) {
        ++count;
        if (*c == '\n') {
            break;
        }
        ++c;
    }
    line->AppendBytes(text->data + *position, count);
    *position += count;
    return true;
}

extern "C" inline bool ShaderLineIsDirective(ShaderCompilerBufferAllocator *line, i32 *position) {
    for (i32 i = 0; i < line->length; ++i) {
        u8 c = line->data[i];
        if (c != ' ' && c != '\t') {
            if (c == '#') {
                *position = i;
                return true;
            }
            break;
        }
    }
    return false;
}

inline void ShaderCompilerParser::AppendTextLine(const ShaderCompilerBufferAllocator &line) {
    text.AppendBytes(line.data, line.length);
}

i32 ShaderConditionPrecedence(const char *token) {
    if (strcmp(token, "&&") == 0) {
        return 1;
    }
    if (strcmp(token, "||") == 0) {
        return 1;
    }
    if (strcmp(token, "==") == 0) {
        return 2;
    }
    if (strcmp(token, "<=") == 0) {
        return 2;
    }
    if (strcmp(token, ">=") == 0) {
        return 2;
    }
    if (strcmp(token, "<") == 0) {
        return 2;
    }
    if (strcmp(token, ">") == 0) {
        return 2;
    }
    if (strcmp(token, "!=") == 0) {
        return 2;
    }
    if (strcmp(token, "!") == 0) {
        return 3;
    }
    if (strcmp(token, "defined") == 0) {
        return 4;
    }
    if (strcmp(token, "\x80") == 0) {
        return 10;
    }
    return 1000;
}

extern "C" i32 ShaderDeclarationSemantic(ShaderLexicalSlice *slice) {
    if (slice->Equals("default")) {
        return SHADER_SEMANTIC_DEFAULT;
    }
    if (slice->Equals("strict")) {
        return SHADER_SEMANTIC_TEXCOORDX;
    }
    if (slice->Equals("semantic_default")) {
        return SHADER_SEMANTIC_DEFAULT;
    }
    if (slice->Equals("semantic_position")) {
        return SHADER_SEMANTIC_POSITION;
    }
    if (slice->Equals("semantic_position1")) {
        return SHADER_SEMANTIC_POSITION1;
    }
    if (slice->Equals("semantic_vpos")) {
        return SHADER_SEMANTIC_VPOS;
    }
    if (slice->Equals("semantic_normal")) {
        return SHADER_SEMANTIC_NORMAL;
    }
    if (slice->Equals("semantic_tangent")) {
        return SHADER_SEMANTIC_TANGENT;
    }
    if (slice->Equals("semantic_binormal")) {
        return SHADER_SEMANTIC_BINORMAL;
    }
    if (slice->Equals("semantic_bitangent")) {
        return SHADER_SEMANTIC_BINORMAL;
    }
    if (slice->Equals("semantic_tangent1")) {
        return SHADER_SEMANTIC_TANGENT1;
    }
    if (slice->Equals("semantic_colorx")) {
        return SHADER_SEMANTIC_COLORX;
    }
    if (slice->Equals("semantic_color0")) {
        return SHADER_SEMANTIC_COLOR0;
    }
    if (slice->Equals("semantic_color1")) {
        return SHADER_SEMANTIC_COLOR1;
    }
    if (slice->Equals("semantic_fog")) {
        return SHADER_SEMANTIC_FOG;
    }
    if (slice->Equals("semantic_texcoordx")) {
        return SHADER_SEMANTIC_TEXCOORDX;
    }
    if (slice->Equals("semantic_texcoord0")) {
        return SHADER_SEMANTIC_TEXCOORD0;
    }
    if (slice->Equals("semantic_texcoord1")) {
        return SHADER_SEMANTIC_TEXCOORD1;
    }
    if (slice->Equals("semantic_texcoord2")) {
        return SHADER_SEMANTIC_TEXCOORD2;
    }
    if (slice->Equals("semantic_texcoord3")) {
        return SHADER_SEMANTIC_TEXCOORD3;
    }
    if (slice->Equals("semantic_texcoord4")) {
        return SHADER_SEMANTIC_TEXCOORD4;
    }
    if (slice->Equals("semantic_texcoord5")) {
        return SHADER_SEMANTIC_TEXCOORD5;
    }
    if (slice->Equals("semantic_texcoord6")) {
        return SHADER_SEMANTIC_TEXCOORD6;
    }
    if (slice->Equals("semantic_texcoord7")) {
        return SHADER_SEMANTIC_TEXCOORD7;
    }
    if (slice->Equals("semantic_blendIndices0")) {
        return SHADER_SEMANTIC_BLENDINDICES0;
    }
    if (slice->Equals("semantic_blendWeight0")) {
        return SHADER_SEMANTIC_BLENDWEIGHT0;
    }
    if (slice->Equals("semantic_index")) {
        return SHADER_SEMANTIC_INDEX;
    }
    return SHADER_SEMANTIC_CUSTOM;
}

// Links a new node at the current insertion point.
inline void ShaderCompilerParser::AppendNode(ShaderParserNode *node) {
    if (tail == NULL) {
        head = node;
        tail = &node->next;
    } else {
        *tail = node;
        tail = &node->next;
    }
}

inline bool ShaderCompilerParser::NextIncludeDirectory(const char *paths, i32 *cursor, char *directory) {
    if (*cursor >= (i32)strlen(paths)) {
        return false;
    }
    paths += *cursor;
    while (*paths != 0 && *paths != ';') {
        *directory++ = *paths++;
        ++*cursor;
    }
    *directory = 0;
    if (*paths == ';') {
        ++*cursor;
    }
    return true;
}

/* #pragma nu2_debug: accepted, but does nothing in this build. */
inline void ShaderCompilerParser::ParseDebug(ShaderCompilerBufferAllocator *input, i32 *cursor) {
}

extern "C" void ShaderParserNuError(void) {
}

SAGA_DEFINE_VUVEC_SET()
SAGA_DEFINE_VUVEC_CONSTANTS()
