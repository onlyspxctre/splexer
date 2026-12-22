#include <cmocka.h>
#include <splexer.h>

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
    assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

TEST(splexer_test_tokenize_empty) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, sp_cstr_slice("")), 0);
    assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

TEST(splexer_test_tokenize_whitespace) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, sp_cstr_slice("                   ")), 0);
    assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 0);
}

// Tests non-nullterminated string views passed into the source.
TEST(splexer_test_tokenize_slice) {
    Splexer *splexer = *state;
    assert_int_equal(splexer_init(splexer, (Sp_String_View) {.ptr = "Fortnite", .count = 3}), 0);
    assert_int_equal(splexer_tokenize(splexer), SPLEXER_EOF);
    assert_int_equal(splexer->tokens.count, 1);
    assert_true(sp_sv_eq(&splexer->tokens.data[0].sv, &sp_cstr_slice("For")));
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

static const struct CMUnitTest splexer_tests[] = {
    REGISTER_TEST(splexer_test_init_nullptr),
    REGISTER_TEST(splexer_test_init_uninitialized),
    REGISTER_TEST(splexer_test_tokenize_zeroed),
    REGISTER_TEST(splexer_test_tokenize_empty),
    REGISTER_TEST(splexer_test_tokenize_whitespace),
    REGISTER_TEST(splexer_test_tokenize_slice),
    REGISTER_TEST(splexer_test_identifiers),
    REGISTER_TEST(splexer_test_keywords_as_identifiers),
    REGISTER_TEST(splexer_test_identifier_boundaries),
    REGISTER_TEST(splexer_test_integer_literals),
    REGISTER_TEST(splexer_test_integer_suffixes),
    REGISTER_TEST(splexer_test_integer_boundaries),
    REGISTER_TEST(splexer_test_integer_suffix_before_period),
};

int main(void) { return cmocka_run_group_tests(splexer_tests, NULL, NULL); }
