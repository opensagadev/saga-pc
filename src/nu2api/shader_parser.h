#pragma once

#include "nu2api/nucore/common.h"

struct ShaderConditionNode;

#ifdef __cplusplus

struct ShaderParserNode {   // size 0x8
    i32 kind;               // 0x0
    ShaderParserNode *next; // 0x4
    ShaderParserNode(i32 kind);
};

struct ShaderParserTextNode : ShaderParserNode { // size 0x10
    char *bytes;                                 // 0x8
    i32 count;                                   // 0xc
    ShaderParserTextNode(char *bytes, i32 count);
};

struct ShaderParserMacroNode : ShaderParserNode { // size 0x10
    char *name;                                   // 0x8
    char *value;                                  // 0xc
    ShaderParserMacroNode(char *name, char *value);
};

struct ShaderParserUndefNode : ShaderParserNode { // size 0xc
    char *name;                                   // 0x8
    ShaderParserUndefNode(char *name);
};

struct ShaderParserBranchNode : ShaderParserNode { // size 0x14
    ShaderParserNode *if_true;                     // 0x08
    ShaderParserNode *if_false;                    // 0x0c
    struct ShaderConditionNode *condition;         // 0x10
    ShaderParserBranchNode(struct ShaderConditionNode *condition);
};

struct ShaderParserToggle : ShaderParserNode { // size 0xc
    u8 enabled;                                // 0x8
    u8 unknown_9[3];                           // 0x9
    ShaderParserToggle(u8 enabled);
};

struct ShaderParserReference : ShaderParserNode { // size 0x14
    u32 flags;                                    // 0x08
    i32 alias_depth;                              // 0x0c
    char *name;                                   // 0x10
    ShaderParserReference(u32 flags, i32 alias_depth, char *name);
};

struct ShaderParserDeclaration : ShaderParserNode { // size 0x28
    u32 flags;                                      // 0x08
    i32 type;                                       // 0x0c
    i32 array_count;                                // 0x10
    char *name;                                     // 0x14
    i32 semantic;                                   // 0x18
    char *custom_semantic;                          // 0x1c
    i32 vertex_register;                            // 0x20
    i32 pixel_register;                             // 0x24
    ShaderParserDeclaration(u32 flags, i32 type, i32 array_count, char *name, i32 semantic, char *custom_semantic, i32 vertex_register,
                            i32 pixel_register);
};

struct ShaderParserEmit : ShaderParserNode { // size 0xc
    u32 flags;                               // 0x8
    ShaderParserEmit(u32 flags);
};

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
class ShaderCompilerParser;
#ifdef SAGA_SHADER_PARSER_TYPES
#include <vector>

template <class T> inline void SafeDeleteArray(T *&pointer) {
    if (pointer != NULL) {
        delete[] pointer;
        pointer = NULL;
    }
}

struct ShaderParserInclude {              // size 0x14
    const char *name;                     // 0x00
    ShaderCompilerBufferAllocator buffer; // 0x04

  private:
    friend class ShaderCompilerParser;

    ShaderParserInclude(const char *name, i32 size) : name(name), buffer(size, true) {
    }

    ~ShaderParserInclude() {
        SafeDeleteArray(name);
    }
};

/* ShaderCompilerParser::ParseDeclaration: the token each state of the #pragma parser expects (nu2_use,
 * nu2_declare, nu2_anchorPoint, nu2_showDefine). */
#define SHADER_PARSE_KEYWORD 0
#define SHADER_PARSE_SHOW_DEFINE_VALUE 1
#define SHADER_PARSE_USE_OPEN 2
#define SHADER_PARSE_USE_STORAGE 3
#define SHADER_PARSE_USE_COMMA 4
#define SHADER_PARSE_USE_NAME 5 /* after any number of '*' */
#define SHADER_PARSE_USE_CLOSE 6
#define SHADER_PARSE_DECLARE_OPEN 7
#define SHADER_PARSE_DECLARE_STORAGE 8
#define SHADER_PARSE_DECLARE_SHARED_UNIFORM 9
#define SHADER_PARSE_DECLARE_REGISTER 10 /* vreg or freg of a uniform, or the comma */
#define SHADER_PARSE_DECLARE_REGISTER2 11
#define SHADER_PARSE_DECLARE_STORAGE_COMMA 12
#define SHADER_PARSE_DECLARE_TYPE 13
#define SHADER_PARSE_DECLARE_ARRAY 14 /* '[' or the comma */
#define SHADER_PARSE_DECLARE_ARRAY_COUNT 15
#define SHADER_PARSE_DECLARE_ARRAY_CLOSE 16
#define SHADER_PARSE_DECLARE_ARRAY_COMMA 17
#define SHADER_PARSE_DECLARE_NAME 18
#define SHADER_PARSE_DECLARE_NAME_COMMA 19
#define SHADER_PARSE_DECLARE_SEMANTIC 20
#define SHADER_PARSE_DECLARE_CLOSE 21
#define SHADER_PARSE_ANCHOR_OPEN 22
#define SHADER_PARSE_ANCHOR_STORAGE 23
#define SHADER_PARSE_ANCHOR_CLOSE 24
#define SHADER_PARSE_DONE 26

/* ShaderCompilerParser::ProcessDirective: the token each state of the directive parser expects. */
#define SHADER_DIRECTIVE_KEYWORD 0
#define SHADER_DIRECTIVE_DEFINE_NAME 1
#define SHADER_DIRECTIVE_DEFINE_VALUE 2
#define SHADER_DIRECTIVE_UNDEF_NAME 3
#define SHADER_DIRECTIVE_INCLUDE_PATH 4
#define SHADER_DIRECTIVE_DONE 5

class ShaderCompilerParser { // size 0x45c
  public:
    char include_directories[0x100];             // 0x000
    std::vector<ShaderParserInclude *> includes; // 0x100
    ShaderLexicalReader lexer;                   // 0x110
    u8 reserved_111[3];                          // 0x111
    ShaderParserNode *head;                      // 0x114
    ShaderParserNode **tail;                     // 0x118
    VirtualStackAllocator *arena;                // 0x11c
    u8 emit_text;                                // 0x120
    u8 reserved_121[3];                          // 0x121
    ShaderCompilerBufferAllocator text;          // 0x124
    ShaderParserBranchNode *branches[100];       // 0x134
    i32 branch_count;                            // 0x2c4
    ShaderParserBranchNode *scopes[100];         // 0x2c8
    i32 scope_count;                             // 0x458
    ShaderCompilerParser();
    ~ShaderCompilerParser();
    void SetIncludeDirectories(const char *);
    bool NextIncludeDirectory(const char *, i32 *, char *);
    bool ReadLine(const ShaderCompilerBufferAllocator *text, i32 *position, ShaderCompilerBufferAllocator *line);
    void ClearIncludes();
    ShaderCompilerBufferAllocator *LoadInclude(const char *);
    void ProcessDirective(ShaderCompilerBufferAllocator *, i32 *);
    void LoadSourceLines(ShaderCompilerBufferAllocator *, i32);
    ShaderParserNode *Parse(ShaderCompilerBufferAllocator *, i32, u8, VirtualStackAllocator *);
    void FlushText();
    char *CopyToArena(const char *string);
    void AppendNode(ShaderParserNode *node);
    void DefineMacro(const char *name, const char *value);
    void UndefineMacro(const char *name);
    void BeginIf(ShaderConditionNode *condition);
    void BeginElse();
    void BeginElseIf(ShaderConditionNode *condition);
    void EndIf();
    void ParseDeclaration(ShaderCompilerBufferAllocator *, i32 *);
    void ParseDebug(ShaderCompilerBufferAllocator *, i32 *);
    void SetShowDefinitions(u8);
    void UseDeclaration(u32, i32, const char *);
    void AddDeclaration(u32, i32, i32, const char *, i32, const char *, i32, i32);
    void EmitDeclarations(u32);
    ShaderConditionNode *ParseExpression(ShaderCompilerBufferAllocator *input, i32 *cursor);
    void AppendTextLine(const ShaderCompilerBufferAllocator &line);
};

i32 ShaderConditionPrecedence(const char *token);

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

#endif
#endif
