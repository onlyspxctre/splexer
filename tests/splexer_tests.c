#include <cmocka.h>
#include <splexer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Splexer_Token_Type type;
    const char *spelling;
    union {
        size_t suffix_count;
        Splexer_Operator_Type op_type;
    };
} Expected_Token;

#define EXPECTED_ID(name) \
    (Expected_Token) { .type = SPLEXER_TOK_ID, .spelling = (name) }

#define EXPECTED_INT(name, count) \
    (Expected_Token) { .type = SPLEXER_TOK_IntLiteral, .spelling = (name), .suffix_count = (count) }

#define EXPECTED_FLOAT(name, count) \
    (Expected_Token) { .type = SPLEXER_TOK_FloatLiteral, .spelling = (name), .suffix_count = (count) }

#define EXPECTED_SQSTR(name) \
    (Expected_Token) { .type = SPLEXER_TOK_SQStringLiteral, .spelling = (name) }

#define EXPECTED_DQSTR(name) \
    (Expected_Token) { .type = SPLEXER_TOK_DQStringLiteral, .spelling = (name) }

#define EXPECTED_OP(name, op) \
    (Expected_Token) { .type = SPLEXER_TOK_Operator, .spelling = (name), .op_type = (op) }

#define EXPECTED_UNKNOWN(name) \
    (Expected_Token) { .type = SPLEXER_TOK_Unknown, .spelling = (name) }

static Splexer_Return_Code tokenize_all(Splexer *splexer) {
    Splexer_Return_Code status;
    do {
        status = splexer_tokenize(splexer);
    } while (status == SPLEXER_OK);
    return status;
}

static void assert_tokens(const Splexer *splexer, const Expected_Token *expected, const size_t expected_count) {
    assert_int_equal(expected_count, splexer->tokens.count);

    for (size_t i = 0; i < expected_count; ++i) {
        const Expected_Token *expected_token = &expected[i];
        const Splexer_Token *actual_token = &splexer->tokens.data[i];

        assert_int_equal(expected_token->type, actual_token->type);
        assert_non_null(actual_token->sv.ptr);
        assert_true(sp_sv_eq(&sp_cstr_slice(expected_token->spelling), &actual_token->sv));

        switch (expected_token->type) {
            case SPLEXER_TOK_IntLiteral:
            case SPLEXER_TOK_FloatLiteral:
                assert_int_equal(expected_token->suffix_count, actual_token->suffix_count);
                break;
            case SPLEXER_TOK_Operator:
                assert_int_equal(expected_token->op_type, actual_token->op_type);
                break;
            default:
                break;
        }
    }
}

#define TEST(func) static void func(void **state)
#define REGISTER_TEST(func) cmocka_unit_test_setup_teardown(func, splexer_test_setup, splexer_test_teardown)

#define ARRAY_COUNT(array) (sizeof(array) / sizeof(*array))

static int splexer_test_setup(void **state) {
    Splexer *splexer = calloc(1, sizeof(*splexer));
    if (!splexer) {
        return -1;
    }

    *state = splexer;

    return 0;
}

static int splexer_test_teardown(void **state) {
    Splexer *splexer = *state;
    if (!splexer) {
        return -1;
    }

    splexer_destroy(splexer);
    free(splexer);
    return 0;
}

TEST(splexer_test_init_nullptr) {
    (void) state;

    Splexer *nullobj = NULL;
    assert_int_not_equal(splexer_init(nullobj, (Sp_String_View) {0}), 0);
}

TEST(splexer_test_init_uninitialized) {
    Splexer *splexer = *state;
    assert_int_not_equal(splexer_init(splexer, (Sp_String_View) {.ptr = NULL, .count = 5}), 0);
}

TEST(splexer_test_tokenize_zeroed) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, (Sp_String_View) {0}), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

TEST(splexer_test_tokenize_empty) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, sp_cstr_slice("")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

TEST(splexer_test_tokenize_whitespace) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, sp_cstr_slice("    \n\t\r\n     \n\t\r\n          ")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

TEST(splexer_test_tokenize_eof) {
    Splexer *splexer = *state;
    const char *nospace = "x";
    const char *spaced = "x ";

        assert_int_equal(splexer_init(splexer, sp_cstr_slice(nospace)), 0);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_OK);
        assert_int_equal(splexer->tokens.count, 1);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
        assert_int_equal(splexer->tokens.count, 1);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
        assert_int_equal(splexer->tokens.count, 1);
        splexer_destroy(splexer);

        assert_int_equal(splexer_init(splexer, sp_cstr_slice(spaced)), 0);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_OK);
        assert_int_equal(splexer->tokens.count, 1);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
        assert_int_equal(splexer->tokens.count, 1);
        assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
        assert_int_equal(splexer->tokens.count, 1);
        splexer_destroy(splexer);
}

// Tests non-nullterminated string views passed into the source.
TEST(splexer_test_tokenize_slice) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, (Sp_String_View) {.ptr = "Fortnite", .count = 3}), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 1);
    assert_true(sp_sv_eq(&splexer->tokens.data[0].sv, &sp_cstr_slice("For")));
}

TEST(splexer_test_tokenize_unterminated) {
    Splexer *splexer = *state;

    static const char unterminated[] = {
        'F',
        'O',
        'R',
    };
    assert_int_equal(splexer_init(splexer, (Sp_String_View) {.ptr = unterminated, .count = sizeof(unterminated)}), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 1);
    assert_true(sp_sv_eq(&splexer->tokens.data[0].sv, &sp_cstr_slice("FOR")));
}

TEST(splexer_test_source_ownership) {
    (void) state;
    Splexer splexer = {0};
    const char original[] = "foo += 42u64;";
    char *source = malloc(sizeof(original));
    assert_non_null(source);
    memcpy(source, original, sizeof(original));

    const Sp_String_View view = {.ptr = source, .count = sizeof(original) - 1};
    assert_int_equal(splexer_init(&splexer, view), 0);
    assert_ptr_equal(splexer.src_sv.ptr, source);
    assert_memory_equal(source, original, sizeof(original));

    assert_int_equal(tokenize_all(&splexer), SPLEXER_EOF);
    assert_int_equal(splexer.tokens.count, 4);
    assert_ptr_equal(splexer.tokens.data[0].sv.ptr, source);
    assert_ptr_equal(splexer.tokens.data[1].sv.ptr, source + 4);
    assert_ptr_equal(splexer.tokens.data[2].sv.ptr, source + 7);
    assert_ptr_equal(splexer.tokens.data[3].sv.ptr, source + 12);
    assert_memory_equal(source, original, sizeof(original));

    splexer_destroy(&splexer);
    assert_memory_equal(source, original, sizeof(original));
    free(source);
}

TEST(splexer_test_identifiers) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_ID("foo"),
        EXPECTED_ID("_foo"),
        EXPECTED_ID("_"),
        EXPECTED_ID("foo123"),
        EXPECTED_ID("__foo_bar"),
        EXPECTED_ID("Foo_2B"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("foo _foo\t_ foo123\n__foo_bar Foo_2B")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_keywords_as_identifiers) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_ID("if"),
        EXPECTED_ID("else"),
        EXPECTED_ID("while"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("if else while")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_identifier_boundaries) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_ID("foo"),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_ID("bar"),
        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_ID("length"),
        EXPECTED_OP(";", SPLEXER_OP_Semicolon),
        EXPECTED_ID("baz"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("foo+bar.length;baz")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_integer_literals) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_INT("0", 0),
        EXPECTED_INT("123456789", 0),
        EXPECTED_INT("340282366920938463463374607431768211456", 0),
    };

    // The last literal is 2^128. Recognition must not depend on machine integer widths.
    assert_int_equal(splexer_init(splexer, sp_cstr_slice("0 123456789 340282366920938463463374607431768211456")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_integer_suffixes) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_INT("42u", 1),
        EXPECTED_INT("42u64", 3),
        EXPECTED_INT("7", 0),
        EXPECTED_INT("123ULL", 3),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("42u 42u64 7 123ULL")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_integer_boundaries) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_OP("-", SPLEXER_OP_Minus),
        EXPECTED_INT("42", 0),
        EXPECTED_OP(";", SPLEXER_OP_Semicolon),
        EXPECTED_INT("123", 0),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_INT("456", 0),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("-42;123+456")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_integer_suffix_before_period) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_INT("42u64", 3),
        EXPECTED_FLOAT(".5", 0),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("42u64.5")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_float_literals) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_FLOAT("0.0", 0),
        EXPECTED_FLOAT("3.14", 0),
        EXPECTED_FLOAT("123.456", 0),
        EXPECTED_FLOAT("0.000001", 0),
        EXPECTED_FLOAT("0001.2500", 0),
        EXPECTED_FLOAT("1.", 0),
        EXPECTED_FLOAT(".5", 0),
        EXPECTED_FLOAT(".0", 0),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("0.0 3.14 123.456 0.000001 0001.2500 1. .5 .0")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_float_suffixes) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_FLOAT("3.14f", 1),
        EXPECTED_FLOAT("3.14F", 1),
        EXPECTED_FLOAT("3.14f32", 3),
        EXPECTED_FLOAT("3.14f64", 3),
        EXPECTED_FLOAT("3.14L", 1),
        EXPECTED_FLOAT(".5f", 1),
        EXPECTED_FLOAT(".5f32", 3),
        EXPECTED_FLOAT("1.f", 1),
        EXPECTED_FLOAT("1.0custom123", 9),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("3.14f 3.14F 3.14f32 3.14f64 3.14L .5f .5f32 1.f 1.0custom123")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_float_boundaries) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_OP("-", SPLEXER_OP_Minus),
        EXPECTED_FLOAT("3.14", 0),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_FLOAT(".5", 0),
        EXPECTED_FLOAT("3.14", 0),
        EXPECTED_OP(";", SPLEXER_OP_Semicolon),
        EXPECTED_FLOAT("1.5", 0),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_FLOAT("2.5", 0),
        EXPECTED_FLOAT("3.14f", 1),
        EXPECTED_OP("*", SPLEXER_OP_Asterisk),
        EXPECTED_INT("2", 0),
        EXPECTED_FLOAT("1.0", 0),
        EXPECTED_OP("==", SPLEXER_OP_Equality),
        EXPECTED_FLOAT("2.0", 0),
        EXPECTED_OP("(", SPLEXER_OP_LeftParen),
        EXPECTED_FLOAT("3.14", 0),
        EXPECTED_OP(")", SPLEXER_OP_RightParen),
        EXPECTED_FLOAT("3.14", 0),
        EXPECTED_OP(",", SPLEXER_OP_Comma),
        EXPECTED_FLOAT("2.71", 0),
        EXPECTED_FLOAT("1.", 0),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_FLOAT("2.", 0),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("-3.14 +.5 3.14; 1.5+2.5 3.14f*2 1.0==2.0 (3.14) 3.14,2.71 1.+2.")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_period_disambiguation) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_ID("foo"),

        EXPECTED_ID("foo"),
        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_ID("bar"),

        EXPECTED_ID("foo"),
        EXPECTED_FLOAT(".5", 0),

        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_OP(".", SPLEXER_OP_Period),

        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_FLOAT(".5", 0),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice(".foo foo.bar foo.5 .. ..5")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_operator_registry) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_OP("(", SPLEXER_OP_LeftParen),
        EXPECTED_OP(")", SPLEXER_OP_RightParen),
        EXPECTED_OP("{", SPLEXER_OP_LeftBraces),
        EXPECTED_OP("}", SPLEXER_OP_RightBraces),
        EXPECTED_OP(";", SPLEXER_OP_Semicolon),
        EXPECTED_OP(",", SPLEXER_OP_Comma),
        EXPECTED_OP(".", SPLEXER_OP_Period),
        EXPECTED_OP("->", SPLEXER_OP_Arrow),
        EXPECTED_OP("=", SPLEXER_OP_Assign),
        EXPECTED_OP("==", SPLEXER_OP_Equality),
        EXPECTED_OP("!=", SPLEXER_OP_Inequality),
        EXPECTED_OP("<", SPLEXER_OP_Less),
        EXPECTED_OP(">", SPLEXER_OP_Greater),
        EXPECTED_OP("<=", SPLEXER_OP_LessEq),
        EXPECTED_OP(">=", SPLEXER_OP_GreaterEq),
        EXPECTED_OP("+", SPLEXER_OP_Plus),
        EXPECTED_OP("-", SPLEXER_OP_Minus),
        EXPECTED_OP("*", SPLEXER_OP_Asterisk),
        EXPECTED_OP("/", SPLEXER_OP_Slash),
        EXPECTED_OP("+=", SPLEXER_OP_PlusEq),
        EXPECTED_OP("-=", SPLEXER_OP_MinusEq),
        EXPECTED_OP("*=", SPLEXER_OP_AsteriskEq),
        EXPECTED_OP("/=", SPLEXER_OP_SlashEq),
        EXPECTED_OP("++", SPLEXER_OP_Increment),
        EXPECTED_OP("--", SPLEXER_OP_Decrement),
        EXPECTED_OP("<<", SPLEXER_OP_ShiftLeft),
        EXPECTED_OP(">>", SPLEXER_OP_ShiftRight),
        EXPECTED_OP("<<=", SPLEXER_OP_ShiftLeftEq),
        EXPECTED_OP(">>=", SPLEXER_OP_ShiftRightEq),
        EXPECTED_OP("&&", SPLEXER_OP_AndAnd),
        EXPECTED_OP("||", SPLEXER_OP_OrOr),
        EXPECTED_OP("#", SPLEXER_OP_Pound),
    };

    assert_int_equal(ARRAY_COUNT(expected), SPLEXER_OP_Unknown);
    for (size_t i = 0; i < ARRAY_COUNT(expected); ++i) {
        assert_int_equal(splexer_init(splexer, sp_cstr_slice(expected[i].spelling)), 0);
        assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
        assert_tokens(splexer, &expected[i], 1);
        splexer_destroy(splexer);
    }
}

typedef struct {
    const char *source;
    Expected_Token expected[3];
} Operator_Case;

static void assert_operator_cases(Splexer *splexer, const Operator_Case *cases, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        const Operator_Case *test = &cases[i];
        size_t n = 0;
        while (n < ARRAY_COUNT(test->expected) && test->expected[n].spelling) {
            ++n;
        }

        assert_int_equal(splexer_init(splexer, sp_cstr_slice(test->source)), 0);
        assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
        assert_tokens(splexer, test->expected, n);
        splexer_destroy(splexer);
    }
}

TEST(splexer_test_operator_maximal_munch) {
    Splexer *splexer = *state;
    const Operator_Case cases[] = {
        {"+++", {EXPECTED_OP("++", SPLEXER_OP_Increment), EXPECTED_OP("+", SPLEXER_OP_Plus)}},
        {"---", {EXPECTED_OP("--", SPLEXER_OP_Decrement), EXPECTED_OP("-", SPLEXER_OP_Minus)}},
        {"++++", {EXPECTED_OP("++", SPLEXER_OP_Increment), EXPECTED_OP("++", SPLEXER_OP_Increment)}},
        {"----", {EXPECTED_OP("--", SPLEXER_OP_Decrement), EXPECTED_OP("--", SPLEXER_OP_Decrement)}},
        {"===", {EXPECTED_OP("==", SPLEXER_OP_Equality), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {"====", {EXPECTED_OP("==", SPLEXER_OP_Equality), EXPECTED_OP("==", SPLEXER_OP_Equality)}},
        {"!==", {EXPECTED_OP("!=", SPLEXER_OP_Inequality), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {"<<<", {EXPECTED_OP("<<", SPLEXER_OP_ShiftLeft), EXPECTED_OP("<", SPLEXER_OP_Less)}},
        {">>>", {EXPECTED_OP(">>", SPLEXER_OP_ShiftRight), EXPECTED_OP(">", SPLEXER_OP_Greater)}},
        {"<<<=", {EXPECTED_OP("<<", SPLEXER_OP_ShiftLeft), EXPECTED_OP("<=", SPLEXER_OP_LessEq)}},
        {">>>=", {EXPECTED_OP(">>", SPLEXER_OP_ShiftRight), EXPECTED_OP(">=", SPLEXER_OP_GreaterEq)}},
        {"<<==", {EXPECTED_OP("<<=", SPLEXER_OP_ShiftLeftEq), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {">>==", {EXPECTED_OP(">>=", SPLEXER_OP_ShiftRightEq), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {"++=", {EXPECTED_OP("++", SPLEXER_OP_Increment), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {"--=", {EXPECTED_OP("--", SPLEXER_OP_Decrement), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
        {"-->", {EXPECTED_OP("--", SPLEXER_OP_Decrement), EXPECTED_OP(">", SPLEXER_OP_Greater)}},
        {"->=", {EXPECTED_OP("->", SPLEXER_OP_Arrow), EXPECTED_OP("=", SPLEXER_OP_Assign)}},
    };

    assert_operator_cases(splexer, cases, ARRAY_COUNT(cases));
}

TEST(splexer_test_operator_adjacency) {
    Splexer *splexer = *state;
    const Operator_Case cases[] = {
        {"+-", {EXPECTED_OP("+", SPLEXER_OP_Plus), EXPECTED_OP("-", SPLEXER_OP_Minus)}},
        {"+=-=", {EXPECTED_OP("+=", SPLEXER_OP_PlusEq), EXPECTED_OP("-=", SPLEXER_OP_MinusEq)}},
        {"*=/=", {EXPECTED_OP("*=", SPLEXER_OP_AsteriskEq), EXPECTED_OP("/=", SPLEXER_OP_SlashEq)}},
        {"<= >=", {EXPECTED_OP("<=", SPLEXER_OP_LessEq), EXPECTED_OP(">=", SPLEXER_OP_GreaterEq)}},
        {"<=>", {EXPECTED_OP("<=", SPLEXER_OP_LessEq), EXPECTED_OP(">", SPLEXER_OP_Greater)}},
        {"=>", {EXPECTED_OP("=", SPLEXER_OP_Assign), EXPECTED_OP(">", SPLEXER_OP_Greater)}},
        {"==!=", {EXPECTED_OP("==", SPLEXER_OP_Equality), EXPECTED_OP("!=", SPLEXER_OP_Inequality)}},
        {"&&||", {EXPECTED_OP("&&", SPLEXER_OP_AndAnd), EXPECTED_OP("||", SPLEXER_OP_OrOr)}},
        {"<<=>>=", {EXPECTED_OP("<<=", SPLEXER_OP_ShiftLeftEq), EXPECTED_OP(">>=", SPLEXER_OP_ShiftRightEq)}},
        {"();", {EXPECTED_OP("(", SPLEXER_OP_LeftParen), EXPECTED_OP(")", SPLEXER_OP_RightParen), EXPECTED_OP(";", SPLEXER_OP_Semicolon)}},
        {"{};", {EXPECTED_OP("{", SPLEXER_OP_LeftBraces), EXPECTED_OP("}", SPLEXER_OP_RightBraces), EXPECTED_OP(";", SPLEXER_OP_Semicolon)}},
        {";;", {EXPECTED_OP(";", SPLEXER_OP_Semicolon), EXPECTED_OP(";", SPLEXER_OP_Semicolon)}},
        {",,", {EXPECTED_OP(",", SPLEXER_OP_Comma), EXPECTED_OP(",", SPLEXER_OP_Comma)}},
        {"**", {EXPECTED_OP("*", SPLEXER_OP_Asterisk), EXPECTED_OP("*", SPLEXER_OP_Asterisk)}},
    };

    assert_operator_cases(splexer, cases, ARRAY_COUNT(cases));
}

TEST(splexer_test_string_literals) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_DQSTR("hello; world"),
        EXPECTED_SQSTR("a\tb"),
        EXPECTED_DQSTR("it's"),
        EXPECTED_SQSTR("say \"hi\""),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("\"hello; world\" 'a\tb' \"it's\" 'say \"hi\"'")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_adjacent_strings) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_DQSTR(""),
        EXPECTED_SQSTR(""),
        EXPECTED_DQSTR("a"),
        EXPECTED_SQSTR("b"),
        EXPECTED_OP(";", SPLEXER_OP_Semicolon),
        EXPECTED_ID("next"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("\"\"''\"a\"'b';next")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_raw_string_escapes) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_DQSTR("a\\n\\t\\\"b"),
        EXPECTED_SQSTR("it\\'s"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("\"a\\n\\t\\\"b\" 'it\\'s'")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_comment_delimiters_in_strings) {
    Splexer *splexer = *state;
    const Splexer_Comment_Rule line = {
        .start_pattern = sp_cstr_slice("//"),
        .policy = SPLEXER_COMMENT_IGNORE,
    };
    const Splexer_Comment_Rule block = {
        .start_pattern = sp_cstr_slice("/*"),
        .end_pattern = sp_cstr_slice("*/"),
        .policy = SPLEXER_COMMENT_REJECT,
    };
    const Expected_Token expected[] = {
        EXPECTED_DQSTR("// hello"),
        EXPECTED_SQSTR("/* hello */"),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("\"// hello\" '/* hello */'")), 0);
    assert_int_equal(splexer_comment_rule_register(splexer, &line), 0);
    assert_int_equal(splexer_comment_rule_register(splexer, &block), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_string_escape_parity) {
    Splexer *splexer = *state;
    const char quotes[] = {'"', '\''};
    const char *prefixes[] = {"", "abc"};
    enum { MAX_SLASHES = 16 };

    for (size_t q = 0; q < ARRAY_COUNT(quotes); ++q) {
        for (size_t p = 0; p < ARRAY_COUNT(prefixes); ++p) {
            for (size_t n = 0; n <= MAX_SLASHES; ++n) {
                char body[sizeof("abc") + MAX_SLASHES + 1];
                size_t len = strlen(prefixes[p]);
                memcpy(body, prefixes[p], len);
                memset(body + len, '\\', n);
                len += n;
                // An odd run escapes the first quote, making it part of the body.
                if (n % 2) body[len++] = quotes[q];
                body[len] = '\0';

                char source[sizeof(body) + 2];
                snprintf(source, sizeof(source), "%c%s%c", quotes[q], body, quotes[q]);
                const Expected_Token expected[] = {
                    quotes[q] == '"' ? EXPECTED_DQSTR(body) : EXPECTED_SQSTR(body),
                };

                assert_int_equal(splexer_init(splexer, sp_cstr_slice(source)), 0);
                assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
                assert_tokens(splexer, expected, ARRAY_COUNT(expected));
                splexer_destroy(splexer);
            }
        }
    }
}

TEST(splexer_test_unterminated_strings) {
    Splexer *splexer = *state;
    const char *sources[] = {
        "\"",
        "'",
        "\"abc",
        "'abc",
        "\"abc\\\"",
        "'abc\\'",
        "\"abc\\",
        "'abc\\",
    };

    for (size_t i = 0; i < ARRAY_COUNT(sources); ++i) {
        assert_int_equal(splexer_init(splexer, sp_cstr_slice(sources[i])), 0);
        assert_int_equal(tokenize_all(splexer), SPLEXER_ERROR);
        assert_int_equal(splexer->tokens.count, 0);
        splexer_destroy(splexer);
    }
}

TEST(splexer_test_newline_in_strings) {
    Splexer *splexer = *state;
    const char *sources[] = {
        "\"\n\"",
        "'\n'",
        "\"abc\ndef\"",
        "'abc\ndef'",
    };

    for (size_t i = 0; i < ARRAY_COUNT(sources); ++i) {
        assert_int_equal(splexer_init(splexer, sp_cstr_slice(sources[i])), 0);
        assert_int_equal(tokenize_all(splexer), SPLEXER_ERROR);
        assert_int_equal(splexer->tokens.count, 0);
        splexer_destroy(splexer);
    }
}

TEST(splexer_test_unterminated_string_after_tokens) {
    Splexer *splexer = *state;
    const Expected_Token expected[] = {
        EXPECTED_ID("msg"),
        EXPECTED_OP("=", SPLEXER_OP_Assign),
    };

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("msg = \"unfinished")), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_ERROR);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

TEST(splexer_test_comment_registration) {
    Splexer *splexer = *state;
    Splexer_Comment_Rule rule = {.policy = SPLEXER_COMMENT_IGNORE};

    assert_int_equal(splexer_init(splexer, (Sp_String_View) {0}), 0);
    assert_int_not_equal(splexer_comment_rule_register(splexer, NULL), 0);  // null rule
    assert_int_not_equal(splexer_comment_rule_register(splexer, &rule), 0); // no start pattern

    rule.start_pattern = sp_cstr_slice("//");
    assert_int_not_equal(splexer_comment_rule_register(NULL, &rule), 0); // null splexer object
    assert_int_equal(splexer_comment_rule_register(splexer, &rule), 0);
    rule.policy = SPLEXER_COMMENT_REJECT;
    assert_int_not_equal(splexer_comment_rule_register(splexer, &rule), 0); // no duplicate start pattern rules
}

TEST(splexer_test_comment_ignore) {
    Splexer *splexer = *state;
    const Splexer_Comment_Rule line = {
        .start_pattern = sp_cstr_slice("//"),
        .policy = SPLEXER_COMMENT_IGNORE,
    };
    const Splexer_Comment_Rule block = {
        .start_pattern = sp_cstr_slice("/*"),
        .end_pattern = sp_cstr_slice("*/"),
        .policy = SPLEXER_COMMENT_IGNORE,
    };
    const Expected_Token expected[] = {EXPECTED_ID("a"), EXPECTED_ID("b"), EXPECTED_ID("c")};

    assert_int_equal(splexer_init(splexer, sp_cstr_slice("a// ignore\nb/* multi\nline */c")), 0);
    assert_int_equal(splexer_comment_rule_register(splexer, &line), 0);
    assert_int_equal(splexer_comment_rule_register(splexer, &block), 0);
    assert_int_equal(tokenize_all(splexer), SPLEXER_EOF);
    assert_tokens(splexer, expected, ARRAY_COUNT(expected));
}

static const struct CMUnitTest splexer_tests[] = {
    cmocka_unit_test(splexer_test_init_nullptr),
    REGISTER_TEST(splexer_test_init_uninitialized),
    REGISTER_TEST(splexer_test_tokenize_zeroed),
    REGISTER_TEST(splexer_test_tokenize_empty),
    REGISTER_TEST(splexer_test_tokenize_whitespace),
    REGISTER_TEST(splexer_test_tokenize_eof),
    REGISTER_TEST(splexer_test_tokenize_slice),
    REGISTER_TEST(splexer_test_tokenize_unterminated),
    cmocka_unit_test(splexer_test_source_ownership),
    REGISTER_TEST(splexer_test_identifiers),
    REGISTER_TEST(splexer_test_keywords_as_identifiers),
    REGISTER_TEST(splexer_test_identifier_boundaries),
    REGISTER_TEST(splexer_test_integer_literals),
    REGISTER_TEST(splexer_test_integer_suffixes),
    REGISTER_TEST(splexer_test_integer_boundaries),
    REGISTER_TEST(splexer_test_integer_suffix_before_period),
    REGISTER_TEST(splexer_test_float_literals),
    REGISTER_TEST(splexer_test_float_suffixes),
    REGISTER_TEST(splexer_test_float_boundaries),
    REGISTER_TEST(splexer_test_period_disambiguation),
    REGISTER_TEST(splexer_test_operator_registry),
    REGISTER_TEST(splexer_test_operator_maximal_munch),
    REGISTER_TEST(splexer_test_operator_adjacency),
    REGISTER_TEST(splexer_test_string_literals),
    REGISTER_TEST(splexer_test_adjacent_strings),
    REGISTER_TEST(splexer_test_raw_string_escapes),
    REGISTER_TEST(splexer_test_comment_delimiters_in_strings),
    REGISTER_TEST(splexer_test_string_escape_parity),
    REGISTER_TEST(splexer_test_unterminated_strings),
    REGISTER_TEST(splexer_test_newline_in_strings),
    REGISTER_TEST(splexer_test_unterminated_string_after_tokens),
    REGISTER_TEST(splexer_test_comment_registration),
    REGISTER_TEST(splexer_test_comment_ignore),
};

int main(void) { return cmocka_run_group_tests(splexer_tests, NULL, NULL); }
