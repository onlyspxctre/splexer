#ifndef SPLEXER_H
#define SPLEXER_H

#include <stdbool.h>
#include <stdio.h>

#include <sptl.h>

typedef enum {
    SPLEXER_TOK_ID,
    SPLEXER_TOK_IntLiteral,
    SPLEXER_TOK_FloatLiteral,
    SPLEXER_TOK_DQStringLiteral,
    SPLEXER_TOK_SQStringLiteral,
    SPLEXER_TOK_LeftParen,
    SPLEXER_TOK_RightParen,
    SPLEXER_TOK_LeftBraces,
    SPLEXER_TOK_RightBraces,
    SPLEXER_TOK_Semicolon,
    SPLEXER_TOK_Comma,
    SPLEXER_TOK_Period,
    SPLEXER_TOK_Arrow,
    SPLEXER_TOK_Assign,
    SPLEXER_TOK_Equality,
    SPLEXER_TOK_Inequality,
    SPLEXER_TOK_Less,
    SPLEXER_TOK_Greater,
    SPLEXER_TOK_LessEq,
    SPLEXER_TOK_GreaterEq,
    SPLEXER_TOK_Plus,
    SPLEXER_TOK_Minus,
    SPLEXER_TOK_Asterisk,
    SPLEXER_TOK_Slash,
    SPLEXER_TOK_PlusEq,
    SPLEXER_TOK_MinusEq,
    SPLEXER_TOK_AsteriskEq,
    SPLEXER_TOK_SlashEq,
    SPLEXER_TOK_Increment,
    SPLEXER_TOK_Decrement,
    SPLEXER_TOK_ShiftLeft,
    SPLEXER_TOK_ShiftRight,
    SPLEXER_TOK_ShiftLeftEq,
    SPLEXER_TOK_ShiftRightEq,
    SPLEXER_TOK_AndAnd,
    SPLEXER_TOK_OrOr,
    SPLEXER_TOK_Pound,
    SPLEXER_TOK_Unknown,
} Splexer_Tokens;

static const char *SPLEXER_TOKEN_REGISTRY[] = {
    [SPLEXER_TOK_LeftParen] = "(",
    [SPLEXER_TOK_RightParen] = ")",
    [SPLEXER_TOK_LeftBraces] = "{",
    [SPLEXER_TOK_RightBraces] = "}",
    [SPLEXER_TOK_Semicolon] = ";",
    [SPLEXER_TOK_Comma] = ",",
    [SPLEXER_TOK_Period] = ".",
    [SPLEXER_TOK_Arrow] = "->",
    [SPLEXER_TOK_Assign] = "=",
    [SPLEXER_TOK_Equality] = "==",
    [SPLEXER_TOK_Inequality] = "!=",
    [SPLEXER_TOK_Less] = "<",
    [SPLEXER_TOK_Greater] = ">",
    [SPLEXER_TOK_LessEq] = "<=",
    [SPLEXER_TOK_GreaterEq] = ">=",
    [SPLEXER_TOK_Plus] = "+",
    [SPLEXER_TOK_Minus] = "-",
    [SPLEXER_TOK_Asterisk] = "*",
    [SPLEXER_TOK_Slash] = "/",
    [SPLEXER_TOK_PlusEq] = "+=",
    [SPLEXER_TOK_MinusEq] = "-=",
    [SPLEXER_TOK_AsteriskEq] = "*=",
    [SPLEXER_TOK_SlashEq] = "/=",
    [SPLEXER_TOK_Increment] = "++",
    [SPLEXER_TOK_Decrement] = "--",
    [SPLEXER_TOK_ShiftLeft] = "<<",
    [SPLEXER_TOK_ShiftRight] = ">>",
    [SPLEXER_TOK_ShiftLeftEq] = "<<=",
    [SPLEXER_TOK_ShiftRightEq] = ">>=",
    [SPLEXER_TOK_AndAnd] = "&&",
    [SPLEXER_TOK_OrOr] = "||",
    [SPLEXER_TOK_Pound] = "#",
};

static const char *SPLEXER_TOKENS_LITERAL[] = {
    [SPLEXER_TOK_ID] = "SPLEXER_TOK_ID",
    [SPLEXER_TOK_IntLiteral] = "SPLEXER_TOK_IntLiteral",
    [SPLEXER_TOK_FloatLiteral] = "SPLEXER_TOK_FloatLiteral",
    [SPLEXER_TOK_DQStringLiteral] = "SPLEXER_TOK_DQStringLiteral",
    [SPLEXER_TOK_SQStringLiteral] = "SPLEXER_TOK_SQStringLiteral",
    [SPLEXER_TOK_LeftParen] = "SPLEXER_TOK_LeftParen",
    [SPLEXER_TOK_RightParen] = "SPLEXER_TOK_RightParen",
    [SPLEXER_TOK_LeftBraces] = "SPLEXER_TOK_LeftBraces",
    [SPLEXER_TOK_RightBraces] = "SPLEXER_TOK_RightBraces",
    [SPLEXER_TOK_Semicolon] = "SPLEXER_TOK_Semicolon",
    [SPLEXER_TOK_Comma] = "SPLEXER_TOK_Comma",
    [SPLEXER_TOK_Period] = "SPLEXER_TOK_Period",
    [SPLEXER_TOK_Arrow] = "SPLEXER_TOK_Arrow",
    [SPLEXER_TOK_Assign] = "SPLEXER_TOK_Assign",
    [SPLEXER_TOK_Equality] = "SPLEXER_TOK_Equality",
    [SPLEXER_TOK_Inequality] = "SPLEXER_TOK_Inequality",
    [SPLEXER_TOK_Less] = "SPLEXER_TOK_Less",
    [SPLEXER_TOK_Greater] = "SPLEXER_TOK_Greater",
    [SPLEXER_TOK_LessEq] = "SPLEXER_TOK_LessEq",
    [SPLEXER_TOK_GreaterEq] = "SPLEXER_TOK_GreaterEq",
    [SPLEXER_TOK_Plus] = "SPLEXER_TOK_Plus",
    [SPLEXER_TOK_Minus] = "SPLEXER_TOK_Minus",
    [SPLEXER_TOK_Asterisk] = "SPLEXER_TOK_Asterisk",
    [SPLEXER_TOK_Slash] = "SPLEXER_TOK_Slash",
    [SPLEXER_TOK_PlusEq] = "SPLEXER_TOK_PlusEq",
    [SPLEXER_TOK_MinusEq] = "SPLEXER_TOK_MinusEq",
    [SPLEXER_TOK_AsteriskEq] = "SPLEXER_TOK_AsteriskEq",
    [SPLEXER_TOK_SlashEq] = "SPLEXER_TOK_SlashEq",
    [SPLEXER_TOK_Increment] = "SPLEXER_TOK_Increment",
    [SPLEXER_TOK_Decrement] = "SPLEXER_TOK_Decrement",
    [SPLEXER_TOK_ShiftLeft] = "SPLEXER_TOK_ShiftLeft",
    [SPLEXER_TOK_ShiftRight] = "SPLEXER_TOK_ShiftRight",
    [SPLEXER_TOK_ShiftLeftEq] = "SPLEXER_TOK_ShiftLeftEq",
    [SPLEXER_TOK_ShiftRightEq] = "SPLEXER_TOK_ShiftRightEq",
    [SPLEXER_TOK_AndAnd] = "SPLEXER_TOK_AndAnd",
    [SPLEXER_TOK_OrOr] = "SPLEXER_TOK_OrOr",
    [SPLEXER_TOK_Pound] = "SPLEXER_TOK_Pound",
    [SPLEXER_TOK_Unknown] = "SPLEXER_TOK_Unknown",
};

typedef struct {
    Splexer_Tokens type;
    Sp_String_View sv;
    union {
        struct {
            long value;
            Sp_String_View suffixes;
        } int_lit;
        struct {
            double value;
            Sp_String_View suffixes;
        } float_lit;
    };
} Splexer_Token;

typedef struct Splexer_Token_Table_Entry {
    Splexer_Tokens type;
    Sp_String_View sv;
    struct Splexer_Token_Table_Entry *next;
} Splexer_Token_Table_Entry;

typedef struct {
    Sp_Arena arena;
    Splexer_Token_Table_Entry *data[256];
} Splexer_Token_Table;

typedef struct {
    size_t line;
    size_t col;
} Splexer_Token_Line;

typedef enum {
    SPLEXER_STATE_IDLE,
    SPLEXER_STATE_TOKENIZE,
    SPLEXER_STATE_COMMENT,
    SPLEXER_STATE_MULTICOMMENT,
    SPLEXER_STATE_TERMINATE,
} Splexer_State;

typedef enum {
    SPLEXER_OK = 0,
    SPLEXER_ERROR = 1,
    SPLEXER_EOF = 2,
} Splexer_Return_Code;

typedef enum {
    SPLEXER_COMMENT_IGNORE,
    SPLEXER_COMMENT_REJECT,
} Splexer_Comment_Policy;

typedef struct {
    Sp_String_View start_pattern;
    Sp_String_View end_pattern;
    Splexer_Comment_Policy policy;
} Splexer_Comment_Rule;

typedef struct {
    Sp_String_Builder file;
    size_t file_idx;
    Sp_Dynamic_Array(size_t) eols;

    Splexer_Token_Table tok_table;

    Splexer_Token tok;

    Sp_Dynamic_Array(Splexer_Token) tokens;
    Splexer_State state;

    Sp_Dynamic_Array(Splexer_Comment_Rule) comment_rules;
} Splexer;

/*
 * Returns 1 (true) if `c` is a valid character in an identifier, and 0 (false) if not.
 */
SPExtern bool splexer_char_is_valid_id(char c);

/*
 * Initializes an instance of Splexer. Returns 1 if splexer is NULL or path is invalid, and 0 otherwise.
 */
SPExtern int splexer_init(Splexer *splexer, const char *path);
/*
 * Registers an `Splexer_Comment_Rule` with an instance of `Splexer`.
 */
SPExtern int splexer_comment_rule_register(Splexer *splexer, const Splexer_Comment_Rule *rule);

typedef enum {
    SPLEXER_APPEND_REJECT = 0,
    SPLEXER_APPEND_CONTINUE = 1,
    SPLEXER_APPEND_CONSUME = 2,
    SPLEXER_APPEND_ERROR = 3,
} Splexer_Append_Code;

/* Evaluates whether a given character `c` could be appended to the current working token in `Splexer`.
 *
 * Return Codes:
 * SPLEXER_APPEND_REJECT leaves the character for the next token.
 * SPLEXER_APPEND_CONTINUE extends the current token.
 * SPLEXER_APPEND_CONSUME consumes a delimiter without adding it to the token text.
 * SPLEXER_APPEND_ERROR indicates the current character is invalid in the scope of the current token.
 */
SPExtern Splexer_Append_Code splexer_token_append(Splexer *splexer, const char *c);

SPExtern Splexer_Token_Line splexer_token_get_line(Splexer *splexer, const Splexer_Token *token);

SPExtern void splexer_token_clear(Splexer *splexer);

SPExtern Splexer_Return_Code splexer_tokenize(Splexer *splexer);

SPExtern void splexer_destroy(Splexer *splexer);

#endif
