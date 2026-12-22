#include <cmocka.h>
#include <splexer.h>

#define TEST(__name__) static void __name__(void **state)
#define REGISTER_TEST(__func__) cmocka_unit_test_setup_teardown((__func__), splexer_test_setup, splexer_test_teardown)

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
    assert_int_equal(memcmp(splexer, &(Splexer) {0}, sizeof(*splexer)), 0);
    free(splexer);
    return 0;
}

TEST(splexer_test_init_nullptr) {
    (void) state;

    Splexer *nullobj = NULL;
    assert_int_not_equal(splexer_init(nullobj, (Sp_String_View) {0}), 0);
}

TEST(splexer_test_init_uninitialized) {
    (void) state;

    Splexer splexer = {0};
    assert_int_not_equal(splexer_init(&splexer, (Sp_String_View) {.ptr = NULL, .count = 5}), 0);
}

TEST(splexer_test_tokenize_zeroed) {
    (void) state;

    Splexer splexer = {0};
    assert_int_equal(splexer_init(&splexer, (Sp_String_View) {0}), 0);
    assert_int_equal(splexer_tokenize(&splexer), SPLEXER_EOF);
    assert_int_equal(splexer.tokens.count, 0);
}

TEST(splexer_test_tokenize_empty) {
    (void) state;

    Splexer splexer = {0};
    assert_int_equal(splexer_init(&splexer, sp_cstr_slice("")), 0);
    assert_int_equal(splexer_tokenize(&splexer), SPLEXER_EOF);
    assert_int_equal(splexer.tokens.count, 0);
}

TEST(splexer_test_tokenize_whitespace) {
    (void) state;

    Splexer splexer = {0};
    assert_int_equal(splexer_init(&splexer, sp_cstr_slice("                   ")), 0);
    assert_int_equal(splexer_tokenize(&splexer), SPLEXER_EOF);
    assert_int_equal(splexer.tokens.count, 0);
}

// Tests non-nullterminated string views passed into the source.
TEST(splexer_test_tokenize_slice) {
    (void) state;

    Splexer splexer = {0};
    assert_int_equal(splexer_init(&splexer, (Sp_String_View) {.ptr = "Fortnite", .count = 3}), 0);
    assert_int_equal(splexer_tokenize(&splexer), SPLEXER_EOF);
    assert_int_equal(splexer.tokens.count, 1);
    assert_true(sp_sv_eq(&splexer.tokens.data[0].sv, &sp_cstr_slice("For")));
}

static const struct CMUnitTest splexer_tests[] = {
    REGISTER_TEST(splexer_test_init_nullptr),
    REGISTER_TEST(splexer_test_init_uninitialized),
    REGISTER_TEST(splexer_test_tokenize_zeroed),
    REGISTER_TEST(splexer_test_tokenize_empty),
    REGISTER_TEST(splexer_test_tokenize_whitespace),
    REGISTER_TEST(splexer_test_tokenize_slice),
};

int main(void) { return cmocka_run_group_tests(splexer_tests, NULL, NULL); }
