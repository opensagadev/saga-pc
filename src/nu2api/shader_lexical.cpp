#include "gamelib/util/CRC16.h"
#include "gamelib/util/gamelib_util_types.h"
#include "nu2api/shader_parser.h"
#include "nu2api/nucore/nuvuvec.h"

SAGA_DEFINE_VUVEC_CONSTANTS()
char ShaderLexicalClasses[256] = {0};

extern "C" void ShaderLexicalClassesInit(void) {
    if (ShaderLexicalClasses['A'] != 0) {
        return;
    }
    ShaderLexicalClasses['_'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['Z'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['z'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['Y'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['y'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['X'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['x'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['W'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['w'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['V'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['v'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['U'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['u'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['T'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['t'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['S'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['s'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['R'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['r'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['Q'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['q'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['P'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['p'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['O'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['o'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['N'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['n'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['M'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['m'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['L'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['l'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['K'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['k'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['J'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['j'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['I'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['i'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['H'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['h'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['G'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['g'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['F'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['f'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['E'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['e'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['D'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['d'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['C'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['c'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['B'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['b'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['A'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['a'] = SHADER_CHAR_IDENTIFIER;
    ShaderLexicalClasses['9'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['8'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['7'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['6'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['5'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['4'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['3'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['2'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['1'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['0'] = SHADER_CHAR_DIGIT;
    ShaderLexicalClasses['|'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['&'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['('] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['>'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['<'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['='] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['!'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['-'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['+'] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses[0x80] = SHADER_CHAR_OPERATOR;
    ShaderLexicalClasses['\t'] = SHADER_CHAR_BLANK;
    ShaderLexicalClasses[' '] = SHADER_CHAR_BLANK;
    ShaderLexicalClasses['\n'] = SHADER_CHAR_NEWLINE;
    ShaderLexicalClasses['\r'] = SHADER_CHAR_NEWLINE;
}

inline bool ShaderLexicalReader::IsDigitChar(char c) {
    return (ShaderLexicalClasses[(u8)c] & SHADER_CHAR_DIGIT) != 0;
}

bool ShaderCompilerDictionary::IsNumericToken(const char *text) {
    if (!lexer.IsDigitChar(*text)) {
        return false;
    }
    while (*++text != 0) {
        if (!lexer.IsDigitChar(*text)) {
            return false;
        }
    }
    return true;
}

bool ShaderLexicalSlice::Equals(const char *text) {
    const char *source = begin;
    for (i32 i = 0; i < length; ++i) {
        if (*source != *text) {
            return false;
        }
        ++source;
        ++text;
    }
    return *text == 0;
}

bool ShaderLexicalSlice::StartsWith(const char *text) {
    const char *source = begin;
    while (*text != 0) {
        if (*text++ != *source++) {
            return false;
        }
    }
    return true;
}

char *ShaderLexicalSlice::HeapCopy() {
    char *result = reinterpret_cast<char *>(::operator new(length + 1));
    memcpy(result, begin, length);
    result[length] = 0;
    return result;
}

// noinline: the original calls ArenaCopy out of line from ShaderCompilerParser::ParseExpression; VC8 would inline it
// there.
__declspec(noinline) char *ShaderLexicalSlice::ArenaCopy(VirtualStackAllocator *arena) {
    char *result = reinterpret_cast<char *>(arena->cursor);
    arena->cursor += length + 1;
    memcpy(result, begin, length);
    result[length] = 0;
    return result;
}

i32 ShaderLexicalSlice::AsInteger(i32 skipped_prefix) {
    i32 result = 0;
    const char *p = begin + length - 1;
    i32 multiplier = 1;
    for (i32 i = 0; i < length - skipped_prefix; ++i) {
        result += (*p-- - '0') * multiplier;
        multiplier *= 10;
    }
    return result;
}

bool ShaderLexicalReader::Next(ShaderCompilerBufferAllocator *input, i32 *cursor, ShaderLexicalSlice *slice) {
    const char *p = input->data + *cursor;
    while (*cursor < input->length && ShaderLexicalClasses[(u8)*p] == SHADER_CHAR_BLANK) {
        ++*cursor;
        ++p;
    }
    if (*cursor >= input->length) {
        return false;
    }
    slice->begin = p;
    slice->length = 0;
    i32 first = *cursor;
    if ((ShaderLexicalClasses[(u8)input->data[first]] & SHADER_CHAR_IDENTIFIER) != 0) {
        do {
            ++*cursor;
            ++p;
        } while (*cursor < input->length && (ShaderLexicalClasses[(u8)*p] & (SHADER_CHAR_IDENTIFIER | SHADER_CHAR_DIGIT)) != 0);
        slice->length = *cursor - first;
        return true;
    }
    u8 token = (u8)*p;
    if (IsDigitChar(token)) {
        do {
            ++*cursor;
            ++p;
        } while (*cursor < input->length && IsDigitChar(*p));
        slice->length = *cursor - first;
        return true;
    }
    if (token == '(' || token == ')') {
        *cursor = first + 1;
        slice->length = 1;
        return true;
    }
    if (token == '&') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == token) {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == '|') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == token) {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == '<') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == '=') {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == '>') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == '=') {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == '=') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == '=') {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == ',') {
        *cursor = first + 1;
        slice->length = 1;
        return true;
    }
    if (token == '!') {
        *cursor = first + 1;
        if (*cursor < input->length && (u8)p[1] == '=') {
            ++*cursor;
        }
        slice->length = *cursor - first;
        return true;
    }
    if (token == '"') {
        do {
            ++*cursor;
            ++p;
        } while (*cursor < input->length && *p != '"');
        slice->length = *cursor - first;
        return true;
    }
    if (token == '*') {
        *cursor = first + 1;
        slice->length = 1;
        return true;
    }
    if (token == '[') {
        *cursor = first + 1;
        slice->length = 1;
        return true;
    }
    if (token == ']') {
        *cursor = first + 1;
        slice->length = 1;
        return true;
    }
    return false;
}

/* The accessors below have no caller. */
i32 ShaderLexicalReader::IsWordChar(u8 c) {
    return ShaderLexicalClasses[c] & SHADER_CHAR_IDENTIFIER;
}

i32 ShaderLexicalReader::IsTokenChar(u8 c) {
    return (ShaderLexicalClasses[c] & (SHADER_CHAR_IDENTIFIER | SHADER_CHAR_DIGIT)) != 0;
}

const char *ShaderLexicalSlice::GetBegin() {
    return begin;
}

const char *ShaderLexicalSlice::At(i32 offset) {
    return begin + offset;
}
