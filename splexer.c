#include "splexer.h"
#include <ctype.h>
#include <stddef.h>

bool splexer_char_is_valid_id(char c) {
    if (isalnum(c) || c == '_') {
        return true;
    }
    return false;
}

static inline int splexer_token_lookup(Splexer *splexer, Sp_String_View sv, Splexer_Tokens *output) {
    if (!splexer || !sv.ptr) {
        return -1;
    }

    const Splexer_Token_Table_Entry *entry = splexer->tok_table.data[(unsigned char) sv.ptr[0]];
    while (entry) {
        if (sp_sv_eq(&entry->sv, &sv)) {
            if (output) {
                *output = entry->type;
            }
            return (int) sv.count;
        }

        entry = entry->next;
    }

    return 0;
}

static inline int splexer_token_match(Splexer *splexer, Sp_String_View sv, Splexer_Tokens *output) {
    if (!splexer || !sv.ptr) {
        return -1;
    }

    const Splexer_Token_Table_Entry *entry = splexer->tok_table.data[(unsigned char) sv.ptr[0]];
    while (entry) {
        if (entry->sv.count < sv.count) {
            sv.count = entry->sv.count;
        }
        if (sp_sv_eq(&entry->sv, &sv)) {
            if (output) {
                *output = entry->type;
            }
            return (int) sv.count;
        }

        entry = entry->next;
    }

    return 0;
}

int splexer_init(Splexer *splexer, const char *path) {
    if (!splexer) {
        return 1;
    }

    FILE *f = fopen(path, "rb");
    if (!f) {
        return 1;
    }

    sp_arena_init(&splexer->tok_table.arena, 1024 * 1024);

    for (Splexer_Tokens i = 0; i < SPLEXER_TOK_Unknown; ++i) {
        switch (i) {
            case SPLEXER_TOK_ID:
            case SPLEXER_TOK_IntLiteral:
            case SPLEXER_TOK_FloatLiteral:
            case SPLEXER_TOK_DQStringLiteral:
            case SPLEXER_TOK_SQStringLiteral:
                break;
            default:
                if (!SPLEXER_TOKEN_REGISTRY[i]) {
                    sp_log(SP_WARNING, "No matching token found in kw_table! Skipping...");
                    continue;
                }

                const Sp_String_View sv = sp_cstr_slice(SPLEXER_TOKEN_REGISTRY[i]);
                Splexer_Token_Table_Entry **bucket = &splexer->tok_table.data[(unsigned char) sv.ptr[0]];

                while (*bucket && (*bucket)->sv.count >= sv.count) {
                    if (sp_sv_eq(&sv, &(*bucket)->sv)) {
                        sp_log(SP_ERROR, "splexer_init() attempted to register two duplicate tokens!");
                        sp_arena_destroy(&splexer->tok_table.arena);
                        fclose(f);
                        return 1;
                    }
                    bucket = &(*bucket)->next;
                }

                Splexer_Token_Table_Entry *entry = sp_arena_new(&splexer->tok_table.arena, Splexer_Token_Table_Entry);
                if (!entry) {
                    sp_log(SP_ERROR, "splexer_init() Sp_Arena unable to allocate token table entry");
                    sp_arena_destroy(&splexer->tok_table.arena);
                    fclose(f);
                    return 1;
                }

                entry->type = i;
                entry->sv = sv;
                entry->next = (*bucket);
                (*bucket) = entry;

                break;
        }
    }

    splexer_token_clear(splexer);

    // TODO: fread byte-by-byte is slow, optimization needed
    char buffer;
    size_t count;
    for (count = 0; fread(&buffer, 1, 1, f) != 0; ++count) {
        if (buffer == '\n') {
            sp_da_push(&splexer->eols, count);
        }
        sp_sb_appendf(&splexer->file, "%c", buffer);
    }
    sp_da_push(&splexer->eols, count);

    fclose(f);
    return 0;
}

int splexer_comment_rule_register(Splexer *splexer, const Splexer_Comment_Rule *rule) {
    if (!splexer || !rule) {
        return 1;
    }

    if (rule->start_pattern.count == 0) {
        return 1;
    }

    for (size_t i = 0; i < splexer->comment_rules.count; ++i) {
        Splexer_Comment_Rule *curr = &splexer->comment_rules.data[i];

        if (sp_sv_eq(&curr->start_pattern, &rule->start_pattern)) {
            return 1; // duplicate protection
        }

        if (curr->start_pattern.count < rule->start_pattern.count) {
            sp_da_insert(&splexer->comment_rules, *rule, i);
            return 0;
        }
    }

    sp_da_push(&splexer->comment_rules, *rule);
    return 0;
}

static inline Splexer_Append_Code splexer_token_extend(Splexer *splexer, const char *c) {
    if (!splexer->tok.sv.ptr) {
        splexer->tok.sv.ptr = c;
    }

    ++splexer->tok.sv.count; // if (!splexer->tok.sv.ptr) assert(splexer->tok.sv.count);
    return SPLEXER_APPEND_CONTINUE;
}

Splexer_Append_Code splexer_token_append(Splexer *splexer, const char *c) {
    if (!c) return SPLEXER_APPEND_REJECT;

    switch (splexer->tok.type) {
        case SPLEXER_TOK_ID:
            if (!splexer_char_is_valid_id(*c)) {
                return SPLEXER_APPEND_REJECT;
            }
            break;
        case SPLEXER_TOK_IntLiteral:
            if ((splexer->tok.int_lit.suffixes.count > 0 && isalnum(*c)) || isalpha(*c)) {
                if (!splexer->tok.int_lit.suffixes.ptr) {
                    splexer->tok.int_lit.suffixes.ptr = c;
                    splexer->tok.int_lit.suffixes.count = 1;
                } else {
                    ++splexer->tok.int_lit.suffixes.count;
                }
                return SPLEXER_APPEND_CONTINUE;
            } else if (isdigit(*c)) {
                break;
            } else if (*c == '.') {
                splexer->tok.type = SPLEXER_TOK_FloatLiteral;
                break;
            }
            return SPLEXER_APPEND_REJECT;
        case SPLEXER_TOK_FloatLiteral:
            if ((splexer->tok.float_lit.suffixes.count > 0 && isalnum(*c)) || isalpha(*c)) {
                if (!splexer->tok.float_lit.suffixes.ptr) {
                    splexer->tok.float_lit.suffixes.ptr = c;
                    splexer->tok.float_lit.suffixes.count = 1;
                } else {
                    ++splexer->tok.float_lit.suffixes.count;
                }
                return SPLEXER_APPEND_CONTINUE;
            } else if (isdigit(*c)) {
                break;
            }
            return SPLEXER_APPEND_REJECT;
        case SPLEXER_TOK_DQStringLiteral:
        case SPLEXER_TOK_SQStringLiteral:
            // ending the string literal
            if (*c == '\n') {
                return SPLEXER_APPEND_ERROR;
            }

            if ((splexer->tok.type == SPLEXER_TOK_DQStringLiteral && *c == '\"') || (splexer->tok.type == SPLEXER_TOK_SQStringLiteral && *c == '\'')) {
                if (!splexer->tok.sv.ptr) {
                    splexer->tok.sv.ptr = c;
                    splexer->tok.sv.count = 0;
                    return SPLEXER_APPEND_CONSUME;
                }

                size_t backslashes = 0;
                for (; backslashes < splexer->tok.sv.count; ++backslashes) {
                    if (splexer->tok.sv.ptr[splexer->tok.sv.count - 1 - backslashes] != '\\') {
                        break;
                    }
                }

                if (!(backslashes & 1)) {
                    // even number of backslashes
                    return SPLEXER_APPEND_CONSUME;
                }
            }

            break;
        case SPLEXER_TOK_Unknown:
            if (splexer->tok.sv.count == 0) {
                if (isdigit(*c)) {
                    splexer->tok.type = SPLEXER_TOK_IntLiteral;
                    break;
                }
                switch (*c) {
                    case '\"':
                        splexer->tok.type = SPLEXER_TOK_DQStringLiteral;
                        return SPLEXER_APPEND_CONTINUE;
                    case '\'':
                        splexer->tok.type = SPLEXER_TOK_SQStringLiteral;
                        return SPLEXER_APPEND_CONTINUE;
                }
                if (splexer_char_is_valid_id(*c)) {
                    splexer->tok.type = SPLEXER_TOK_ID;
                    break;
                }
            } else {
                // TODO: getting rid of opts so we're just going to make every unknown tok granular for now
                // In the future, we will be reintroducing the nongranular option.
                return SPLEXER_APPEND_REJECT;
            }

            break;
        default:
            return SPLEXER_APPEND_REJECT;
    }

    return splexer_token_extend(splexer, c);
}

void splexer_token_clear(Splexer *splexer) {
    splexer->tok = (Splexer_Token) {
        .type = SPLEXER_TOK_Unknown,
        .sv = {0},
    };
}

// TODO: replace with more efficient binary search later
Splexer_Token_Line splexer_token_get_line(Splexer *splexer, const Splexer_Token *token) {
    if (!splexer || !token) {
        return (Splexer_Token_Line) {
            .line = SIZE_MAX,
            .col = SIZE_MAX};
    }
    if (token->sv.ptr < splexer->file.data || token->sv.ptr >= splexer->file.data + splexer->file.count) {
        return (Splexer_Token_Line) {0};
    }
    size_t token_start = (size_t) (token->sv.ptr - splexer->file.data);

    Splexer_Token_Line data = {0};
    while (token_start > splexer->eols.data[data.line]) {
        ++data.line;
    }

    if (data.line > 0) {
        data.col = token_start - splexer->eols.data[data.line - 1];
    } else {
        data.col = token_start + 1;
    }

    ++data.line; // data.line is zero-indexed; we want to return the line number one-indexed

    return data;
}

Splexer_Return_Code splexer_tokenize(Splexer *splexer) {
    Splexer_Append_Code tok_status;

    Splexer_Comment_Rule *curr_rule = NULL;

    for (; splexer->file_idx < splexer->file.count;) {
        switch (splexer->state) {
            case SPLEXER_STATE_IDLE:
                if (isspace(splexer->file.data[splexer->file_idx])) {
                    ++splexer->file_idx;
                    continue;
                }

                // Comments
                for (size_t i = 0; i < splexer->comment_rules.count; ++i) {
                    if (splexer->comment_rules.data[i].start_pattern.count > splexer->file.count - splexer->file_idx) {
                        continue;
                    }

                    Sp_String_View file_sv = {
                        .ptr = splexer->file.data + splexer->file_idx,
                        .count = splexer->comment_rules.data[i].start_pattern.count,
                    };

                    if (!sp_sv_eq(&file_sv, &splexer->comment_rules.data[i].start_pattern)) {
                        continue;
                    }

                    if (splexer->comment_rules.data[i].policy == SPLEXER_COMMENT_REJECT) {
                        return SPLEXER_ERROR;
                    }

                    splexer->state = !splexer->comment_rules.data[i].end_pattern.count ? SPLEXER_STATE_COMMENT : SPLEXER_STATE_MULTICOMMENT;
                    curr_rule = &splexer->comment_rules.data[i];
                    splexer->file_idx += curr_rule->start_pattern.count;
                    break;
                }

                if (!curr_rule) {
                    // dispatch to floating point decimals
                    if (splexer->file.count - splexer->file_idx >= 2 && *(splexer->file.data + splexer->file_idx) == '.' && isdigit(*(splexer->file.data + splexer->file_idx + 1))) {
                        splexer->tok.sv = (Sp_String_View) {
                            .ptr = splexer->file.data + splexer->file_idx,
                            .count = 2,
                        };
                        splexer->file_idx += splexer->tok.sv.count;

                        splexer->tok.type = SPLEXER_TOK_FloatLiteral;
                        splexer->state = SPLEXER_STATE_TOKENIZE;
                        break;
                    }

                    Sp_String_View match = (Sp_String_View) {
                        .ptr = splexer->file.data + splexer->file_idx,
                        .count = splexer->file.count - splexer->file_idx,
                    };
                    Splexer_Tokens token_type;
                    int matched = splexer_token_match(splexer,
                                                      match,
                                                      &token_type);

                    if (matched > 0) {
                        splexer->tok.sv = match;
                        splexer->tok.sv.count = (size_t) matched;
                        splexer->tok.type = token_type;

                        splexer->file_idx += splexer->tok.sv.count;
                        goto lex;
                    } else {
                        // fallback to tokenize
                        splexer->state = SPLEXER_STATE_TOKENIZE;
                    }
                }
                break;
            case SPLEXER_STATE_TOKENIZE:
                tok_status = splexer_token_append(splexer, splexer->file.data + splexer->file_idx);
                switch (tok_status) {
                    case SPLEXER_APPEND_REJECT:
                        goto lex;
                    case SPLEXER_APPEND_CONTINUE:
                        ++splexer->file_idx;
                        break;
                    case SPLEXER_APPEND_CONSUME:
                        ++splexer->file_idx;
                        goto lex;
                    case SPLEXER_APPEND_ERROR:
                        return SPLEXER_ERROR;
                }
                break;
            case SPLEXER_STATE_COMMENT:
                if (splexer->file.data[splexer->file_idx] != '\n') {
                    ++splexer->file_idx;
                    continue;
                }
                splexer->state = SPLEXER_STATE_IDLE;
                curr_rule = NULL;
                break;
            case SPLEXER_STATE_MULTICOMMENT:
                if (curr_rule->end_pattern.count > splexer->file.count - splexer->file_idx) {
                    ++splexer->file_idx;
                    continue;
                }

                Sp_String_View file_sv = {
                    .ptr = splexer->file.data + splexer->file_idx,
                    .count = curr_rule->end_pattern.count,
                };

                if (!sp_sv_eq(&file_sv, &curr_rule->end_pattern)) {
                    ++splexer->file_idx;
                    continue;
                }

                splexer->state = SPLEXER_STATE_IDLE;
                splexer->file_idx += curr_rule->end_pattern.count;
                curr_rule = NULL;
                break;
            case SPLEXER_STATE_TERMINATE:
                return SPLEXER_EOF;
        }
    }

    // Reached EOF without escaping a multicomment.
    if (splexer->state == SPLEXER_STATE_MULTICOMMENT) {
        return SPLEXER_ERROR;
    }

    // Unterminated string literal.
    if (splexer->tok.type == SPLEXER_TOK_SQStringLiteral || splexer->tok.type == SPLEXER_TOK_DQStringLiteral) {
        return SPLEXER_ERROR;
    }

lex:
    if (splexer->tok.sv.ptr) {
        switch (splexer->tok.type) {
            case SPLEXER_TOK_IntLiteral:
                splexer->tok.int_lit.value = strtol(splexer->tok.sv.ptr, NULL, 10);
                break;
            case SPLEXER_TOK_FloatLiteral:
                splexer->tok.float_lit.value = strtof(splexer->tok.sv.ptr, NULL);
                break;
            default:
                break;
        }

        sp_da_push(&splexer->tokens, splexer->tok);
    }

    splexer_token_clear(splexer);
    splexer->state = splexer->file_idx >= splexer->file.count ? SPLEXER_STATE_TERMINATE : SPLEXER_STATE_IDLE;
    return splexer->file_idx >= splexer->file.count ? SPLEXER_EOF : SPLEXER_OK;
}

void splexer_destroy(Splexer *splexer) {
    sp_da_free(&splexer->file);
    sp_da_free(&splexer->eols);

    sp_arena_destroy(&splexer->tok_table.arena);

    sp_da_free(&splexer->tokens);

    sp_da_free(&splexer->comment_rules);
}
