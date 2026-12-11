/* filetypes.c - OwlEdit: tipos de archivo, colores y detección
 *
 * Cada tipo dice qué lexer de Lexilla usa, sus palabras clave, cómo se
 * comenta una línea y qué color lleva cada estilo. Los colores son de
 * pocas clases (comentario, texto, palabra clave…), parecidos a los de
 * Geany, así todos los lenguajes se ven del mismo juego.
 *
 * Copyright (C) 2026 Santiago Roland Alvarez (@asterismo)
 *
 * Este programa es software libre: podés redistribuirlo y/o modificarlo
 * bajo los términos de la Licencia Pública General GNU publicada por la
 * Free Software Foundation, versión 3 o (a tu elección) cualquier
 * versión posterior. Se distribuye SIN NINGUNA GARANTÍA. Ver COPYING.
 */
#include <string.h>
#include "owledit.h"

#define RGB(r, g, b) ((r) | ((g) << 8) | ((b) << 16))

/* ---- clases de color --------------------------------------------- */
enum {
    C_DEFAULT, C_COMMENT, C_DOC, C_NUMBER, C_KEYWORD, C_TYPE, C_STRING,
    C_PREPROC, C_OPERATOR, C_REGEX, C_TAG, C_ATTR, C_ENTITY, C_HEADING,
    C_EMPH, C_STRONG, C_CODE, C_VAR, C_ERROR, C_ADDED, C_DELETED,
    C_SECTION, C_KEY, C_FUNC, N_CLASSES
};

typedef struct { int fore; gboolean bold, italic; int back; } Look;

/* -1 en back: el fondo de siempre */
static const Look looks[N_CLASSES] = {
    [C_DEFAULT]  = { RGB(0x1c, 0x1c, 0x1c), FALSE, FALSE, -1 },
    [C_COMMENT]  = { RGB(0xc8, 0x1e, 0x1e), FALSE, FALSE, -1 },   /* rojo, como Geany */
    [C_DOC]      = { RGB(0x3f, 0x5f, 0xbf), FALSE, FALSE, -1 },
    [C_NUMBER]   = { RGB(0x00, 0x7f, 0x00), FALSE, FALSE, -1 },
    [C_KEYWORD]  = { RGB(0x00, 0x00, 0x7f), TRUE,  FALSE, -1 },
    [C_TYPE]     = { RGB(0x00, 0x56, 0xa8), TRUE,  FALSE, -1 },
    [C_STRING]   = { RGB(0xd2, 0x6b, 0x00), FALSE, FALSE, -1 },
    [C_PREPROC]  = { RGB(0x00, 0x7f, 0x7f), FALSE, FALSE, -1 },
    [C_OPERATOR] = { RGB(0x30, 0x10, 0x10), FALSE, FALSE, -1 },
    [C_REGEX]    = { RGB(0x10, 0x50, 0x90), FALSE, FALSE, -1 },
    [C_TAG]      = { RGB(0x00, 0x00, 0x99), TRUE,  FALSE, -1 },
    [C_ATTR]     = { RGB(0x00, 0x7f, 0x7f), FALSE, FALSE, -1 },
    [C_ENTITY]   = { RGB(0x80, 0x00, 0x80), FALSE, FALSE, -1 },
    [C_HEADING]  = { RGB(0x00, 0x00, 0x7f), TRUE,  FALSE, -1 },
    [C_EMPH]     = { RGB(0x1c, 0x1c, 0x1c), FALSE, TRUE,  -1 },
    [C_STRONG]   = { RGB(0x1c, 0x1c, 0x1c), TRUE,  FALSE, -1 },
    [C_CODE]     = { RGB(0x7f, 0x00, 0x7f), FALSE, FALSE, -1 },
    [C_VAR]      = { RGB(0x7f, 0x00, 0x7f), FALSE, FALSE, -1 },
    [C_ERROR]    = { RGB(0xff, 0xff, 0xff), FALSE, FALSE, RGB(0xd0, 0x30, 0x30) },
    [C_ADDED]    = { RGB(0x00, 0x6a, 0x00), FALSE, FALSE, RGB(0xe6, 0xf8, 0xe6) },
    [C_DELETED]  = { RGB(0xa0, 0x00, 0x00), FALSE, FALSE, RGB(0xfb, 0xe8, 0xe8) },
    [C_SECTION]  = { RGB(0x00, 0x00, 0x7f), TRUE,  FALSE, -1 },
    [C_KEY]      = { RGB(0x00, 0x7f, 0x7f), FALSE, FALSE, -1 },
    [C_FUNC]     = { RGB(0x00, 0x56, 0xa8), FALSE, FALSE, -1 },
};

/* los mismos, para el fondo oscuro (colores Tango, como las terminales) */
static const Look looks_dark[N_CLASSES] = {
    [C_DEFAULT]  = { RGB(0xee, 0xee, 0xec), FALSE, FALSE, -1 },
    [C_COMMENT]  = { RGB(0xf0, 0x8c, 0x8c), FALSE, FALSE, -1 },   /* rojo suave */
    [C_DOC]      = { RGB(0x9f, 0xb4, 0xef), FALSE, FALSE, -1 },
    [C_NUMBER]   = { RGB(0x8a, 0xe2, 0x34), FALSE, FALSE, -1 },
    [C_KEYWORD]  = { RGB(0x72, 0x9f, 0xcf), TRUE,  FALSE, -1 },
    [C_TYPE]     = { RGB(0x8c, 0xc4, 0xff), TRUE,  FALSE, -1 },
    [C_STRING]   = { RGB(0xfc, 0xaf, 0x3e), FALSE, FALSE, -1 },
    [C_PREPROC]  = { RGB(0x34, 0xe2, 0xe2), FALSE, FALSE, -1 },
    [C_OPERATOR] = { RGB(0xd3, 0xd7, 0xcf), FALSE, FALSE, -1 },
    [C_REGEX]    = { RGB(0xad, 0x7f, 0xa8), FALSE, FALSE, -1 },
    [C_TAG]      = { RGB(0x72, 0x9f, 0xcf), TRUE,  FALSE, -1 },
    [C_ATTR]     = { RGB(0x34, 0xe2, 0xe2), FALSE, FALSE, -1 },
    [C_ENTITY]   = { RGB(0xad, 0x7f, 0xa8), FALSE, FALSE, -1 },
    [C_HEADING]  = { RGB(0x72, 0x9f, 0xcf), TRUE,  FALSE, -1 },
    [C_EMPH]     = { RGB(0xee, 0xee, 0xec), FALSE, TRUE,  -1 },
    [C_STRONG]   = { RGB(0xee, 0xee, 0xec), TRUE,  FALSE, -1 },
    [C_CODE]     = { RGB(0xe9, 0xb9, 0x6e), FALSE, FALSE, -1 },
    [C_VAR]      = { RGB(0xad, 0x7f, 0xa8), FALSE, FALSE, -1 },
    [C_ERROR]    = { RGB(0xff, 0xff, 0xff), FALSE, FALSE, RGB(0xa4, 0x00, 0x00) },
    [C_ADDED]    = { RGB(0x8a, 0xe2, 0x34), FALSE, FALSE, RGB(0x26, 0x3a, 0x1f) },
    [C_DELETED]  = { RGB(0xef, 0x6a, 0x6a), FALSE, FALSE, RGB(0x46, 0x26, 0x26) },
    [C_SECTION]  = { RGB(0x72, 0x9f, 0xcf), TRUE,  FALSE, -1 },
    [C_KEY]      = { RGB(0x34, 0xe2, 0xe2), FALSE, FALSE, -1 },
    [C_FUNC]     = { RGB(0x8c, 0xc4, 0xff), FALSE, FALSE, -1 },
};

typedef struct { int style, cls; } StyleMap;
#define END { -1, 0 }

/* ---- estilos de cada lexer ---------------------------------------- */
static const StyleMap st_c[] = {
    { SCE_C_COMMENT, C_COMMENT }, { SCE_C_COMMENTLINE, C_COMMENT },
    { SCE_C_COMMENTDOC, C_DOC }, { SCE_C_COMMENTLINEDOC, C_DOC },
    { SCE_C_COMMENTDOCKEYWORD, C_DOC }, { SCE_C_COMMENTDOCKEYWORDERROR, C_DOC },
    { SCE_C_PREPROCESSORCOMMENT, C_COMMENT }, { SCE_C_PREPROCESSORCOMMENTDOC, C_DOC },
    { SCE_C_NUMBER, C_NUMBER }, { SCE_C_WORD, C_KEYWORD }, { SCE_C_WORD2, C_TYPE },
    { SCE_C_GLOBALCLASS, C_TYPE },
    { SCE_C_STRING, C_STRING }, { SCE_C_CHARACTER, C_STRING }, { SCE_C_VERBATIM, C_STRING },
    { SCE_C_STRINGRAW, C_STRING }, { SCE_C_TRIPLEVERBATIM, C_STRING },
    { SCE_C_HASHQUOTEDSTRING, C_STRING }, { SCE_C_STRINGEOL, C_STRING },
    { SCE_C_ESCAPESEQUENCE, C_ENTITY }, { SCE_C_USERLITERAL, C_NUMBER },
    { SCE_C_PREPROCESSOR, C_PREPROC }, { SCE_C_OPERATOR, C_OPERATOR },
    { SCE_C_REGEX, C_REGEX }, { SCE_C_UUID, C_NUMBER }, { SCE_C_TASKMARKER, C_STRONG },
    END
};

static const StyleMap st_python[] = {
    { SCE_P_COMMENTLINE, C_COMMENT }, { SCE_P_COMMENTBLOCK, C_COMMENT },
    { SCE_P_NUMBER, C_NUMBER }, { SCE_P_WORD, C_KEYWORD }, { SCE_P_WORD2, C_TYPE },
    { SCE_P_STRING, C_STRING }, { SCE_P_CHARACTER, C_STRING }, { SCE_P_STRINGEOL, C_STRING },
    { SCE_P_TRIPLE, C_DOC }, { SCE_P_TRIPLEDOUBLE, C_DOC },
    { SCE_P_FSTRING, C_STRING }, { SCE_P_FCHARACTER, C_STRING },
    { SCE_P_FTRIPLE, C_DOC }, { SCE_P_FTRIPLEDOUBLE, C_DOC },
    { SCE_P_CLASSNAME, C_TYPE }, { SCE_P_DEFNAME, C_FUNC },
    { SCE_P_OPERATOR, C_OPERATOR }, { SCE_P_DECORATOR, C_PREPROC }, { SCE_P_ATTRIBUTE, C_DEFAULT },
    END
};

static const StyleMap st_sh[] = {
    { SCE_SH_COMMENTLINE, C_COMMENT }, { SCE_SH_NUMBER, C_NUMBER }, { SCE_SH_WORD, C_KEYWORD },
    { SCE_SH_STRING, C_STRING }, { SCE_SH_CHARACTER, C_STRING }, { SCE_SH_OPERATOR, C_OPERATOR },
    { SCE_SH_SCALAR, C_VAR }, { SCE_SH_PARAM, C_VAR }, { SCE_SH_BACKTICKS, C_PREPROC },
    { SCE_SH_HERE_DELIM, C_PREPROC }, { SCE_SH_HERE_Q, C_STRING }, { SCE_SH_ERROR, C_ERROR },
    END
};

static const StyleMap st_html[] = {
    { SCE_H_TAG, C_TAG }, { SCE_H_TAGUNKNOWN, C_TAG }, { SCE_H_TAGEND, C_TAG },
    { SCE_H_ATTRIBUTE, C_ATTR }, { SCE_H_ATTRIBUTEUNKNOWN, C_ATTR },
    { SCE_H_NUMBER, C_NUMBER }, { SCE_H_DOUBLESTRING, C_STRING }, { SCE_H_SINGLESTRING, C_STRING },
    { SCE_H_VALUE, C_STRING }, { SCE_H_COMMENT, C_COMMENT }, { SCE_H_XCCOMMENT, C_COMMENT },
    { SCE_H_ENTITY, C_ENTITY }, { SCE_H_XMLSTART, C_PREPROC }, { SCE_H_XMLEND, C_PREPROC },
    { SCE_H_CDATA, C_CODE }, { SCE_H_QUESTION, C_PREPROC },
    { SCE_H_SGML_DEFAULT, C_PREPROC }, { SCE_H_SGML_COMMAND, C_PREPROC },
    { SCE_H_SGML_1ST_PARAM, C_PREPROC }, { SCE_H_SGML_DOUBLESTRING, C_STRING },
    { SCE_H_SGML_COMMENT, C_COMMENT },
    /* JavaScript adentro de <script> */
    { SCE_HJ_COMMENT, C_COMMENT }, { SCE_HJ_COMMENTLINE, C_COMMENT }, { SCE_HJ_COMMENTDOC, C_DOC },
    { SCE_HJ_NUMBER, C_NUMBER }, { SCE_HJ_KEYWORD, C_KEYWORD },
    { SCE_HJ_DOUBLESTRING, C_STRING }, { SCE_HJ_SINGLESTRING, C_STRING },
    { SCE_HJ_TEMPLATELITERAL, C_STRING }, { SCE_HJ_STRINGEOL, C_STRING },
    { SCE_HJ_SYMBOLS, C_OPERATOR }, { SCE_HJ_REGEX, C_REGEX },
    /* PHP */
    { SCE_HPHP_WORD, C_KEYWORD }, { SCE_HPHP_NUMBER, C_NUMBER }, { SCE_HPHP_VARIABLE, C_VAR },
    { SCE_HPHP_COMPLEX_VARIABLE, C_VAR }, { SCE_HPHP_HSTRING_VARIABLE, C_VAR },
    { SCE_HPHP_HSTRING, C_STRING }, { SCE_HPHP_SIMPLESTRING, C_STRING },
    { SCE_HPHP_COMMENT, C_COMMENT }, { SCE_HPHP_COMMENTLINE, C_COMMENT },
    { SCE_HPHP_OPERATOR, C_OPERATOR },
    END
};

static const StyleMap st_css[] = {
    { SCE_CSS_TAG, C_TAG }, { SCE_CSS_CLASS, C_TYPE }, { SCE_CSS_ID, C_TYPE },
    { SCE_CSS_PSEUDOCLASS, C_PREPROC }, { SCE_CSS_UNKNOWN_PSEUDOCLASS, C_PREPROC },
    { SCE_CSS_PSEUDOELEMENT, C_PREPROC }, { SCE_CSS_EXTENDED_PSEUDOCLASS, C_PREPROC },
    { SCE_CSS_EXTENDED_PSEUDOELEMENT, C_PREPROC },
    { SCE_CSS_OPERATOR, C_OPERATOR }, { SCE_CSS_IDENTIFIER, C_KEY }, { SCE_CSS_IDENTIFIER2, C_KEY },
    { SCE_CSS_IDENTIFIER3, C_KEY }, { SCE_CSS_UNKNOWN_IDENTIFIER, C_KEY },
    { SCE_CSS_EXTENDED_IDENTIFIER, C_KEY },
    { SCE_CSS_VALUE, C_NUMBER }, { SCE_CSS_COMMENT, C_COMMENT }, { SCE_CSS_IMPORTANT, C_KEYWORD },
    { SCE_CSS_DIRECTIVE, C_KEYWORD }, { SCE_CSS_GROUP_RULE, C_KEYWORD },
    { SCE_CSS_DOUBLESTRING, C_STRING }, { SCE_CSS_SINGLESTRING, C_STRING },
    { SCE_CSS_ATTRIBUTE, C_ATTR }, { SCE_CSS_VARIABLE, C_VAR },
    END
};

static const StyleMap st_markdown[] = {
    { SCE_MARKDOWN_STRONG1, C_STRONG }, { SCE_MARKDOWN_STRONG2, C_STRONG },
    { SCE_MARKDOWN_EM1, C_EMPH }, { SCE_MARKDOWN_EM2, C_EMPH },
    { SCE_MARKDOWN_HEADER1, C_HEADING }, { SCE_MARKDOWN_HEADER2, C_HEADING },
    { SCE_MARKDOWN_HEADER3, C_HEADING }, { SCE_MARKDOWN_HEADER4, C_HEADING },
    { SCE_MARKDOWN_HEADER5, C_HEADING }, { SCE_MARKDOWN_HEADER6, C_HEADING },
    { SCE_MARKDOWN_PRECHAR, C_CODE }, { SCE_MARKDOWN_ULIST_ITEM, C_KEYWORD },
    { SCE_MARKDOWN_OLIST_ITEM, C_KEYWORD }, { SCE_MARKDOWN_BLOCKQUOTE, C_COMMENT },
    { SCE_MARKDOWN_STRIKEOUT, C_COMMENT }, { SCE_MARKDOWN_HRULE, C_PREPROC },
    { SCE_MARKDOWN_LINK, C_DOC }, { SCE_MARKDOWN_CODE, C_CODE }, { SCE_MARKDOWN_CODE2, C_CODE },
    { SCE_MARKDOWN_CODEBK, C_CODE }, { SCE_MARKDOWN_FRONT_MARK, C_PREPROC },
    { SCE_MARKDOWN_FRONT, C_COMMENT }, { SCE_MARKDOWN_FRONT_KEY, C_KEY },
    END
};

static const StyleMap st_make[] = {
    { SCE_MAKE_COMMENT, C_COMMENT }, { SCE_MAKE_PREPROCESSOR, C_PREPROC },
    { SCE_MAKE_IDENTIFIER, C_VAR }, { SCE_MAKE_OPERATOR, C_OPERATOR },
    { SCE_MAKE_TARGET, C_SECTION }, { SCE_MAKE_IDEOL, C_ERROR },
    END
};

static const StyleMap st_yaml[] = {
    { SCE_YAML_COMMENT, C_COMMENT }, { SCE_YAML_IDENTIFIER, C_KEY }, { SCE_YAML_KEYWORD, C_KEYWORD },
    { SCE_YAML_NUMBER, C_NUMBER }, { SCE_YAML_REFERENCE, C_VAR }, { SCE_YAML_DOCUMENT, C_SECTION },
    { SCE_YAML_TEXT, C_STRING }, { SCE_YAML_ERROR, C_ERROR }, { SCE_YAML_OPERATOR, C_OPERATOR },
    END
};

static const StyleMap st_sql[] = {
    { SCE_SQL_COMMENT, C_COMMENT }, { SCE_SQL_COMMENTLINE, C_COMMENT }, { SCE_SQL_COMMENTDOC, C_DOC },
    { SCE_SQL_COMMENTLINEDOC, C_DOC }, { SCE_SQL_NUMBER, C_NUMBER }, { SCE_SQL_WORD, C_KEYWORD },
    { SCE_SQL_WORD2, C_TYPE }, { SCE_SQL_STRING, C_STRING }, { SCE_SQL_CHARACTER, C_STRING },
    { SCE_SQL_OPERATOR, C_OPERATOR }, { SCE_SQL_QUOTEDIDENTIFIER, C_VAR },
    END
};

static const StyleMap st_latex[] = {
    { SCE_L_COMMAND, C_KEYWORD }, { SCE_L_TAG, C_TAG }, { SCE_L_TAG2, C_TAG },
    { SCE_L_MATH, C_NUMBER }, { SCE_L_MATH2, C_NUMBER }, { SCE_L_COMMENT, C_COMMENT },
    { SCE_L_COMMENT2, C_COMMENT }, { SCE_L_VERBATIM, C_CODE }, { SCE_L_SHORTCMD, C_KEYWORD },
    { SCE_L_SPECIAL, C_OPERATOR }, { SCE_L_CMDOPT, C_ATTR }, { SCE_L_ERROR, C_ERROR },
    END
};

static const StyleMap st_rust[] = {
    { SCE_RUST_COMMENTBLOCK, C_COMMENT }, { SCE_RUST_COMMENTLINE, C_COMMENT },
    { SCE_RUST_COMMENTBLOCKDOC, C_DOC }, { SCE_RUST_COMMENTLINEDOC, C_DOC },
    { SCE_RUST_NUMBER, C_NUMBER }, { SCE_RUST_WORD, C_KEYWORD }, { SCE_RUST_WORD2, C_TYPE },
    { SCE_RUST_STRING, C_STRING }, { SCE_RUST_STRINGR, C_STRING }, { SCE_RUST_CHARACTER, C_STRING },
    { SCE_RUST_BYTESTRING, C_STRING }, { SCE_RUST_BYTESTRINGR, C_STRING },
    { SCE_RUST_BYTECHARACTER, C_STRING }, { SCE_RUST_CSTRING, C_STRING }, { SCE_RUST_CSTRINGR, C_STRING },
    { SCE_RUST_OPERATOR, C_OPERATOR }, { SCE_RUST_LIFETIME, C_VAR }, { SCE_RUST_MACRO, C_PREPROC },
    { SCE_RUST_LEXERROR, C_ERROR },
    END
};

static const StyleMap st_fortran[] = {
    { SCE_F_COMMENT, C_COMMENT }, { SCE_F_NUMBER, C_NUMBER }, { SCE_F_STRING1, C_STRING },
    { SCE_F_STRING2, C_STRING }, { SCE_F_STRINGEOL, C_STRING }, { SCE_F_OPERATOR, C_OPERATOR },
    { SCE_F_OPERATOR2, C_KEYWORD }, { SCE_F_WORD, C_KEYWORD }, { SCE_F_WORD2, C_FUNC },
    { SCE_F_WORD3, C_TYPE }, { SCE_F_PREPROCESSOR, C_PREPROC }, { SCE_F_LABEL, C_PREPROC },
    { SCE_F_CONTINUATION, C_OPERATOR },
    END
};

/* ---- palabras clave ----------------------------------------------- */
static const char kw_c[] =
    "auto break case const continue default do else enum extern for goto if inline "
    "register restrict return sizeof static struct switch typedef union volatile while "
    "_Alignas _Alignof _Atomic _Generic _Noreturn _Static_assert _Thread_local "
    "asm typeof NULL TRUE FALSE true false";
static const char ty_c[] =
    "void char short int long float double signed unsigned _Bool _Complex bool "
    "size_t ssize_t off_t ptrdiff_t intptr_t uintptr_t int8_t int16_t int32_t int64_t "
    "uint8_t uint16_t uint32_t uint64_t FILE wchar_t "
    "gboolean gint guint gchar guchar gint64 guint64 gsize gssize gpointer gconstpointer "
    "gdouble gfloat glong gulong goffset";
static const char kw_cpp[] =
    "alignas alignof and asm auto bitand bitor break case catch class compl concept const "
    "consteval constexpr constinit const_cast continue co_await co_return co_yield decltype "
    "default delete do dynamic_cast else enum explicit export extern false final for friend goto "
    "if inline mutable namespace new noexcept not nullptr operator or override private protected "
    "public register reinterpret_cast requires return sizeof static static_assert static_cast "
    "struct switch template this thread_local throw true try typedef typeid typename union using "
    "virtual volatile while xor NULL";
static const char ty_cpp[] =
    "void bool char char8_t char16_t char32_t short int long float double signed unsigned wchar_t "
    "size_t ssize_t int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t "
    "string vector map set list array unique_ptr shared_ptr";
static const char kw_java[] =
    "abstract assert break case catch class const continue default do else enum extends final "
    "finally for goto if implements import instanceof interface native new package private "
    "protected public return static strictfp super switch synchronized this throw throws "
    "transient try volatile while var record yield sealed permits true false null";
static const char ty_java[] =
    "boolean byte char short int long float double void String Object Integer Long Double "
    "Boolean List Map Set";
static const char kw_js[] =
    "async await break case catch class const continue debugger default delete do else export "
    "extends finally for function if import in instanceof let new of return static super switch "
    "this throw try typeof var void while with yield true false null undefined NaN Infinity";
static const char kw_json[] = "true false null";
static const char kw_python[] =
    "False None True and as assert async await break class continue def del elif else except "
    "finally for from global if import in is lambda nonlocal not or pass raise return try "
    "while with yield match case";
static const char ty_python[] =
    "self cls print len range int float str bool list dict set tuple bytes object type open "
    "isinstance super Exception ValueError TypeError KeyError IndexError";
static const char kw_sh[] =
    "if then else elif fi case esac for while until do done in function select time return "
    "break continue exit export local readonly declare typeset unset shift source alias "
    "echo printf read cd pwd test eval exec trap set true false";
static const char kw_js_html[] =
    "async await break case catch class const continue debugger default delete do else export "
    "extends finally for function if import in instanceof let new of return static super switch "
    "this throw try typeof var void while with yield true false null undefined";
static const char kw_php[] =
    "abstract and array as break callable case catch class clone const continue declare default "
    "do echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile extends "
    "final finally fn for foreach function global goto if implements include include_once "
    "instanceof insteadof interface isset list match namespace new or print private protected "
    "public readonly require require_once return static switch throw trait try unset use var "
    "while xor yield true false null";
static const char kw_css[] =
    "color background background-color border margin padding width height display position top "
    "left right bottom font font-size font-family font-weight line-height text-align "
    "text-decoration float clear overflow z-index opacity cursor content flex grid gap "
    "align-items justify-content transition transform box-shadow border-radius min-width "
    "max-width min-height max-height outline visibility white-space vertical-align list-style";
static const char kw_sql[] =
    "select from where insert into values update set delete create table drop alter add index "
    "view primary key foreign references not null unique default and or in is like between "
    "join left right inner outer full on as group by order asc desc having limit offset union "
    "all distinct case when then else end exists begin commit rollback transaction "
    "SELECT FROM WHERE INSERT INTO VALUES UPDATE SET DELETE CREATE TABLE DROP ALTER ADD INDEX "
    "VIEW PRIMARY KEY FOREIGN REFERENCES NOT NULL UNIQUE DEFAULT AND OR IN IS LIKE BETWEEN JOIN "
    "LEFT RIGHT INNER OUTER FULL ON AS GROUP BY ORDER ASC DESC HAVING LIMIT OFFSET UNION ALL "
    "DISTINCT CASE WHEN THEN ELSE END EXISTS BEGIN COMMIT ROLLBACK TRANSACTION";
static const char ty_sql[] =
    "integer int smallint bigint real float double numeric decimal char varchar text date time "
    "timestamp boolean blob serial";
static const char kw_rust[] =
    "as async await break const continue crate dyn else enum extern false fn for if impl in let "
    "loop match mod move mut pub ref return self Self static struct super trait true type "
    "unsafe use where while";
static const char ty_rust[] =
    "bool char i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize f32 f64 str String Vec "
    "Option Result Box Some None Ok Err";
static const char kw_fortran[] =
    "program end module contains use implicit none integer real double precision complex "
    "logical character parameter dimension allocatable intent in out inout subroutine function "
    "call return if then else elseif endif do enddo while select case default exit cycle stop "
    "print write read open close format type interface allocate deallocate result recursive "
    "pure elemental public private save data common equivalence go to continue";
static const char kw_cs[] =
    "abstract as async await base break case catch checked class const continue default delegate "
    "do else enum event explicit extern false finally fixed for foreach get goto if implicit in "
    "init interface internal is lock namespace new null operator out override params private "
    "protected public readonly record ref return sealed set sizeof stackalloc static struct switch "
    "this throw true try typeof unchecked unsafe using value var virtual volatile when where while "
    "yield";
static const char ty_cs[] =
    "bool byte char decimal double dynamic float int long nint nuint object sbyte short string "
    "uint ulong ushort void";
static const char kw_go[] =
    "break case chan const continue default defer else fallthrough for func go goto if import "
    "interface map package range return select struct switch type var true false nil iota";
static const char ty_go[] =
    "any bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune "
    "string uint uint8 uint16 uint32 uint64 uintptr append cap clear close complex copy delete "
    "imag len make max min new panic print println real recover";
static const char kw_yaml[] = "true false yes no null on off";

/* ---- el catálogo -------------------------------------------------- */
static const OwlFileType types[] = {
    /* id         nombre          lexer        palabras {0, 1, …}          estilos      línea  bloque       sangría  extensiones / nombres / #! */
    { "text",     N_("Plain Text"), "null",    { NULL },                   NULL,        NULL,  NULL, NULL,  0,
      "txt;text;log", NULL, NULL },
    { "c",        "C",            "cpp",       { kw_c, ty_c },             st_c,        "//",  "/*", "*/",  0,
      "c;h;xpm", NULL, NULL },
    { "cpp",      "C++",          "cpp",       { kw_cpp, ty_cpp },         st_c,        "//",  "/*", "*/",  0,
      "cpp;cxx;cc;c++;hpp;hxx;hh;h++;ino", NULL, NULL },
    { "csharp",   "C#",           "cpp",       { kw_cs, ty_cs },           st_c,        "//",  "/*", "*/",  4,
      "cs;csx", NULL, NULL },
    { "css",      "CSS",          "css",       { kw_css },                 st_css,      NULL,  "/*", "*/",  0,
      "css;scss;less", NULL, NULL },
    { "fortran",  "Fortran",      "fortran",   { kw_fortran },             st_fortran,  "!",   NULL, NULL,  0,
      "f90;f95;f03;f08;F90;F95", NULL, NULL },
    { "f77",      "Fortran 77",   "f77",       { kw_fortran },             st_fortran,  "C",   NULL, NULL,  0,
      "f;for;f77;F;FOR;F77", NULL, NULL },
    { "go",       "Go",           "cpp",       { kw_go, ty_go },           st_c,        "//",  "/*", "*/",  -1,
      "go", NULL, NULL },
    { "html",     "HTML",         "hypertext", { NULL, kw_js_html, NULL, NULL, kw_php }, st_html, NULL, "<!--", "-->", 0,
      "html;htm;xhtml;shtml;tpl", NULL, NULL },
    { "java",     "Java",         "cpp",       { kw_java, ty_java },       st_c,        "//",  "/*", "*/",  0,
      "java", NULL, NULL },
    { "js",       "JavaScript",   "cpp",       { kw_js },                  st_c,        "//",  "/*", "*/",  0,
      "js;mjs;cjs;jsx;ts;tsx", NULL, "node" },
    { "json",     "JSON",         "cpp",       { kw_json },                st_c,        NULL,  NULL, NULL,  0,
      "json;geojson", NULL, NULL },
    { "latex",    "LaTeX",        "latex",     { NULL },                   st_latex,    "%",   NULL, NULL,  0,
      "tex;sty;cls;ltx;bib", NULL, NULL },
    { "make",     "Makefile",     "makefile",  { NULL },                   st_make,     "#",   NULL, NULL,  -1,
      "mk;mak;make", "Makefile;makefile;GNUmakefile;Makefile.am;Makefile.in", "make" },
    { "markdown", "Markdown",     "markdown",  { NULL },                   st_markdown, NULL,  "<!--", "-->", 0,
      "md;markdown;mkd;mdown", "README;readme", NULL },
    { "php",      "PHP",          "hypertext", { NULL, kw_js_html, NULL, NULL, kw_php }, st_html, "//", "/*", "*/", 0,
      "php;php3;php4;php5;phtml", NULL, "php" },
    { "python",   "Python",       "python",    { kw_python, ty_python },   st_python,   "#",   NULL, NULL,  4,
      "py;pyw;pyi", "SConstruct;SConscript;wscript", "python" },
    { "rust",     "Rust",         "rust",      { kw_rust, ty_rust },       st_rust,     "//",  "/*", "*/",  4,
      "rs", NULL, NULL },
    { "sh",       N_("Shell"),    "bash",      { kw_sh },                  st_sh,       "#",   NULL, NULL,  0,
      "sh;bash;ksh;zsh;csh;SlackBuild;ebuild", ".bashrc;.bash_profile;.profile;.xinitrc;.xsession;"
      "doinst.sh;rc.local;PKGBUILD;configure", "sh;bash;ksh;zsh;dash;ash" },
    { "sql",      "SQL",          "sql",       { kw_sql, ty_sql },         st_sql,      "--",  "/*", "*/",  0,
      "sql", NULL, NULL },
    { "xml",      "XML",          "xml",       { NULL },                   st_html,     NULL,  "<!--", "-->", 0,
      "xml;xsl;xslt;svg;xsd;ui;glade;rss;atom;plist;kml;gpx;xul", NULL, NULL },
    { "yaml",     "YAML",         "yaml",      { kw_yaml },                st_yaml,     "#",   NULL, NULL,  2,
      "yaml;yml", NULL, NULL },
};

int
ft_count(void)
{
    return (int)G_N_ELEMENTS(types);
}

const OwlFileType *
ft_nth(int i)
{
    return (i >= 0 && i < ft_count()) ? &types[i] : NULL;
}

const OwlFileType *
ft_by_id(const char *id)
{
    int i;
    for (i = 0; id && i < ft_count(); i++)
        if (g_str_equal(types[i].id, id))
            return &types[i];
    return &types[0];
}

const char *
ft_name(const OwlFileType *ft)
{
    return _(ft->name);
}

/* ¿está word en la lista «a;b;c»? */
static gboolean
in_list(const char *list, const char *word, gboolean nocase)
{
    const char *p = list;
    size_t      n = strlen(word);

    while (p && *p) {
        const char *e   = strchr(p, ';');
        size_t      len = e ? (size_t)(e - p) : strlen(p);
        if (len == n && (nocase ? g_ascii_strncasecmp(p, word, n) == 0 : strncmp(p, word, n) == 0))
            return TRUE;
        p = e ? e + 1 : NULL;
    }
    return FALSE;
}

/* Tipo de un archivo: por el nombre, por la extensión y, si no, por la
 * primera línea («#!/bin/sh», «<?xml», «<!DOCTYPE html»). */
const OwlFileType *
ft_detect(const char *path, const char *first_line)
{
    char       *base = path ? g_path_get_basename(path) : NULL;
    const char *dot;
    int         i;

    if (base) {
        for (i = 0; i < ft_count(); i++)
            if (types[i].names && in_list(types[i].names, base, FALSE))
                goto found;
        dot = strrchr(base, '.');
        if (dot && dot[1]) {
            /* primero tal cual (F y f no son lo mismo en Fortran), después sin mayúsculas */
            for (i = 0; i < ft_count(); i++)
                if (types[i].exts && in_list(types[i].exts, dot + 1, FALSE))
                    goto found;
            for (i = 0; i < ft_count(); i++)
                if (types[i].exts && in_list(types[i].exts, dot + 1, TRUE))
                    goto found;
        }
    }
    if (first_line && g_str_has_prefix(first_line, "#!")) {
        /* «#!/usr/bin/env python3» o «#!/bin/bash -e»: el nombre del programa */
        char **parts = g_strsplit_set(first_line + 2, " \t\r\n", -1);
        char  *prog  = NULL;
        int    k;
        for (k = 0; parts[k]; k++) {
            char *b;
            if (!*parts[k])
                continue;
            b = g_path_get_basename(parts[k]);
            if (g_str_equal(b, "env") || b[0] == '-') {
                g_free(b);
                continue;
            }
            prog = b;
            break;
        }
        g_strfreev(parts);
        if (prog) {
            /* python3.9 -> python */
            char *q = prog;
            while (*q && !g_ascii_isdigit(*q) && *q != '.')
                q++;
            *q = '\0';
            for (i = 0; i < ft_count(); i++)
                if (types[i].shebangs && in_list(types[i].shebangs, prog, FALSE)) {
                    g_free(prog);
                    goto found;
                }
            g_free(prog);
        }
    }
    if (first_line) {
        if (g_str_has_prefix(first_line, "<?xml")) {
            g_free(base);
            return ft_by_id("xml");
        }
        if (g_ascii_strncasecmp(first_line, "<!DOCTYPE html", 14) == 0 ||
            g_ascii_strncasecmp(first_line, "<html", 5) == 0) {
            g_free(base);
            return ft_by_id("html");
        }
        if (g_str_has_prefix(first_line, "<?php")) {
            g_free(base);
            return ft_by_id("php");
        }
    }
    g_free(base);
    return &types[0];
found:
    g_free(base);
    return &types[i];
}

/* Colores: después de doc_apply_font (que deja todo en el estilo base). */
void
ft_apply_styles(OwlDoc *d)
{
    const StyleMap *m;

    if (!d->ft || !d->ft->styles)
        return;
    for (m = d->ft->styles; m->style >= 0; m++) {
        const Look *l = prefs.dark ? &looks_dark[m->cls] : &looks[m->cls];
        SSM(d, SCI_STYLESETFORE, m->style, l->fore);
        SSM(d, SCI_STYLESETBOLD, m->style, l->bold);
        SSM(d, SCI_STYLESETITALIC, m->style, l->italic);
        if (l->back >= 0) {
            SSM(d, SCI_STYLESETBACK, m->style, l->back);
            SSM(d, SCI_STYLESETEOLFILLED, m->style, m->cls == C_ADDED || m->cls == C_DELETED);
        }
    }
}

/* Cambia el lexer, las palabras clave y los colores de un documento. */
void
ft_apply(OwlDoc *d, const OwlFileType *ft)
{
    int i;

    if (d->large)                 /* archivos grandes: sin colores */
        ft = ft_by_id("text");
    d->ft = ft;
    SSM(d, SCI_SETILEXER, 0, d->large ? NULL : CreateLexer(ft->lexer));
    for (i = 0; i < OWL_FT_KEYWORD_SETS; i++)
        SSM(d, SCI_SETKEYWORDS, i, ft->keywords[i] ? ft->keywords[i] : "");
    /* sin marcar en gris el código de los #if que no corren: confunde */
    SSM(d, SCI_SETPROPERTY, "lexer.cpp.track.preprocessor", "0");
    SSM(d, SCI_SETPROPERTY, "lexer.cpp.allow.dollars", "0");
    /* plegado: los lexers calculan los niveles solo si se lo piden */
    SSM(d, SCI_SETPROPERTY, "fold", prefs.folding ? "1" : "0");
    SSM(d, SCI_SETPROPERTY, "fold.compact", "0");
    SSM(d, SCI_SETPROPERTY, "fold.comment", "1");
    SSM(d, SCI_SETPROPERTY, "fold.preprocessor", "1");
    SSM(d, SCI_SETPROPERTY, "fold.html", "1");
    doc_apply_font(d);            /* vuelve a poner los estilos base y llama a ft_apply_styles */
    doc_fold_margin(d);
    SSM(d, SCI_COLOURISE, 0, -1);
}
