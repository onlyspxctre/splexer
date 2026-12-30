#include "splexer.h"
#include <ctype.h>
#include <stddef.h>

bool splexer_char_is_valid_id(char c) {
    if (isalnum(c) || c == '_') {
        return true;
    }
    return false;
}

static inline int splexer_op_match(Splexer *splexer, Sp_String_View sv, Splexer_Operator_Type *output) {
    if (!splexer || !sv.ptr || !sv.count) {
        return -1;
    }

    const Splexer_Operator *entry = splexer->op_table.data[(unsigned char) sv.ptr[0]];
    while (entry) {
        if (entry->sv.count < sv.count) {
            sv.count = entry->sv.count;
        }
        if (sp_sv_eq(&entry->sv, &sv)) {
            if (output) {
                *output = entry->op_type;
            }
            return (int) sv.count;
        }

        entry = entry->next;
    }

    return 0;
}

int splexer_init(Splexer *splexer, Sp_String_View src_sv) {
    if (!splexer || (!src_sv.ptr && src_sv.count)) {
        return 1;
    }

    sp_arena_init(&splexer->op_table.arena, 1024 * 1024);

    for (Splexer_Operator_Type op_type = 0; op_type < SPLEXER_OP_Unknown; ++op_type) {
        if (!SPLEXER_OP_REGISTRY[op_type]) {
            sp_log(SP_WARNING, "No matching operator found in SPLEXER_OP_REGISTRY! Skipping...");
            continue;
        }

        const Sp_String_View sv = sp_cstr_slice(SPLEXER_OP_REGISTRY[op_type]);
        Splexer_Operator **bucket = &splexer->op_table.data[(unsigned char) sv.ptr[0]];

        while (*bucket && (*bucket)->sv.count >= sv.count) {
            if (sp_sv_eq(&sv, &(*bucket)->sv)) {
                sp_log(SP_ERROR, "splexer_init() attempted to register two duplicate tokens!");
                sp_arena_destroy(&splexer->op_table.arena);
                return 1;
            }
            bucket = &(*bucket)->next;
        }

        Splexer_Operator *entry = sp_arena_new(&splexer->op_table.arena, Splexer_Operator);
        if (!entry) {
            sp_log(SP_ERROR, "splexer_init() Sp_Arena unable to allocate token table entry");
            sp_arena_destroy(&splexer->op_table.arena);
            return 1;
        }

        entry->op_type = op_type;
        entry->sv = sv;
        entry->next = (*bucket);
        (*bucket) = entry;
    }

    splexer_token_clear(splexer);

    size_t offset = 0;
    for (; offset < src_sv.count; ++offset) {
        if (src_sv.ptr[offset] == '\n') {
            sp_da_push(&splexer->eols, offset);
        }
    }

    sp_da_push(&splexer->eols, offset);
    splexer->src_sv = src_sv;

    return 0;
}

int splexer_comment_rule_register(Splexer *splexer, const Splexer_Comment_Rule *rule) {
    if (!splexer || !rule || !rule->start_pattern.count) {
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
    if (!splexer->token.sv.ptr) {
        splexer->token.sv.ptr = c;
    }

    ++splexer->token.sv.count;
    return SPLEXER_APPEND_CONTINUE;
}

Splexer_Append_Code splexer_token_append(Splexer *splexer, const char *c) {
    if (!c) return SPLEXER_APPEND_REJECT;

    switch (splexer->token.type) {
        case SPLEXER_TOK_ID:
            if (!splexer_char_is_valid_id(*c)) {
                return SPLEXER_APPEND_REJECT;
            }
            break;
        case SPLEXER_TOK_IntLiteral:
            if ((splexer->token.suffix_count > 0 && isalnum(*c)) || isalpha(*c)) {
                ++splexer->token.suffix_count;
                break;
            } else if (isdigit(*c)) {
                break;
            } else if (*c == '.' && !splexer->token.suffix_count) {
                splexer->token.type = SPLEXER_TOK_FloatLiteral;
                break;
            }
            return SPLEXER_APPEND_REJECT;
        case SPLEXER_TOK_FloatLiteral:
            if ((splexer->token.suffix_count > 0 && isalnum(*c)) || isalpha(*c)) {
                ++splexer->token.suffix_count;
                break;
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

            if ((splexer->token.type == SPLEXER_TOK_DQStringLiteral && *c == '\"') || (splexer->token.type == SPLEXER_TOK_SQStringLiteral && *c == '\'')) {
                if (!splexer->token.sv.ptr) {
                    splexer->token.sv.ptr = c;
                    splexer->token.sv.count = 0;
                    return SPLEXER_APPEND_CONSUME;
                }

                size_t backslashes = 0;
                for (; backslashes < splexer->token.sv.count; ++backslashes) {
                    if (splexer->token.sv.ptr[splexer->token.sv.count - 1 - backslashes] != '\\') {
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
            if (!splexer->token.sv.count) {
                if (isdigit(*c)) {
                    splexer->token.type = SPLEXER_TOK_IntLiteral;
                    break;
                }
                switch (*c) {
                    case '\"':
                        splexer->token.type = SPLEXER_TOK_DQStringLiteral;
                        return SPLEXER_APPEND_CONTINUE;
                    case '\'':
                        splexer->token.type = SPLEXER_TOK_SQStringLiteral;
                        return SPLEXER_APPEND_CONTINUE;
                }
                if (splexer_char_is_valid_id(*c)) {
                    splexer->token.type = SPLEXER_TOK_ID;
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
    splexer->token = (Splexer_Token) {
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
    if (token->sv.ptr < splexer->src_sv.ptr || token->sv.ptr >= splexer->src_sv.ptr + splexer->src_sv.count) {
        return (Splexer_Token_Line) {0};
    }
    size_t token_start = (size_t) (token->sv.ptr - splexer->src_sv.ptr);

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
    if (!splexer) return SPLEXER_ERROR;
    if (splexer->state == SPLEXER_STATE_TERMINATE) return SPLEXER_EOF;

    Splexer_Append_Code tok_status;

    Splexer_Comment_Rule *curr_rule = NULL;

    for (; splexer->src_offset < splexer->src_sv.count;) {
        switch (splexer->state) {
            case SPLEXER_STATE_IDLE:
                if (isspace(splexer->src_sv.ptr[splexer->src_offset])) {
                    ++splexer->src_offset;
                    continue;
                }

                // Comments
                for (size_t i = 0; i < splexer->comment_rules.count; ++i) {
                    if (splexer->comment_rules.data[i].start_pattern.count > splexer->src_sv.count - splexer->src_offset) {
                        continue;
                    }

                    Sp_String_View file_sv = {
                        .ptr = splexer->src_sv.ptr + splexer->src_offset,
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
                    splexer->src_offset += curr_rule->start_pattern.count;
                    break;
                }

                if (!curr_rule) {
                    // dispatch to floating point decimals
                    if (splexer->src_sv.count - splexer->src_offset >= 2 && *(splexer->src_sv.ptr + splexer->src_offset) == '.' && isdigit(*(splexer->src_sv.ptr + splexer->src_offset + 1))) {
                        splexer->token.sv = (Sp_String_View) {
                            .ptr = splexer->src_sv.ptr + splexer->src_offset,
                            .count = 2,
                        };
                        splexer->src_offset += splexer->token.sv.count;

                        splexer->token.type = SPLEXER_TOK_FloatLiteral;
                        splexer->state = SPLEXER_STATE_TOKENIZE;
                        break;
                    }

                    Sp_String_View match = (Sp_String_View) {
                        .ptr = splexer->src_sv.ptr + splexer->src_offset,
                        .count = splexer->src_sv.count - splexer->src_offset,
                    };
                    int matched = splexer_op_match(splexer,
                                                   match,
                                                   &splexer->token.op_type);

                    if (matched > 0) {
                        splexer->token.sv = match;
                        splexer->token.sv.count = (size_t) matched;
                        splexer->token.type = SPLEXER_TOK_Operator;

                        splexer->src_offset += splexer->token.sv.count;
                        goto lex;
                    } else {
                        // fallback to tokenize
                        splexer->state = SPLEXER_STATE_TOKENIZE;
                    }
                }
                break;
            case SPLEXER_STATE_TOKENIZE:
                tok_status = splexer_token_append(splexer, splexer->src_sv.ptr + splexer->src_offset);
                switch (tok_status) {
                    case SPLEXER_APPEND_REJECT:
                        goto lex;
                    case SPLEXER_APPEND_CONTINUE:
                        ++splexer->src_offset;
                        break;
                    case SPLEXER_APPEND_CONSUME:
                        ++splexer->src_offset;
                        goto lex;
                    case SPLEXER_APPEND_ERROR:
                        return SPLEXER_ERROR;
                }
                break;
            case SPLEXER_STATE_COMMENT:
                if (splexer->src_sv.ptr[splexer->src_offset] != '\n') {
                    ++splexer->src_offset;
                    continue;
                }
                splexer->state = SPLEXER_STATE_IDLE;
                curr_rule = NULL;
                break;
            case SPLEXER_STATE_MULTICOMMENT:
                if (curr_rule->end_pattern.count > splexer->src_sv.count - splexer->src_offset) {
                    ++splexer->src_offset;
                    continue;
                }

                Sp_String_View file_sv = {
                    .ptr = splexer->src_sv.ptr + splexer->src_offset,
                    .count = curr_rule->end_pattern.count,
                };

                if (!sp_sv_eq(&file_sv, &curr_rule->end_pattern)) {
                    ++splexer->src_offset;
                    continue;
                }

                splexer->state = SPLEXER_STATE_IDLE;
                splexer->src_offset += curr_rule->end_pattern.count;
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
    if (splexer->token.type == SPLEXER_TOK_SQStringLiteral || splexer->token.type == SPLEXER_TOK_DQStringLiteral) {
        return SPLEXER_ERROR;
    }

lex:
    splexer->state = splexer->src_offset >= splexer->src_sv.count ? SPLEXER_STATE_TERMINATE : SPLEXER_STATE_IDLE;

    if (splexer->token.sv.ptr) {
        sp_da_push(&splexer->tokens, splexer->token);
        splexer_token_clear(splexer);
        return SPLEXER_OK;
    }
    return SPLEXER_EOF;
}

void splexer_destroy(Splexer *splexer) {
    sp_da_free(&splexer->eols);

    sp_arena_destroy(&splexer->op_table.arena);

    sp_da_free(&splexer->tokens);

    sp_da_free(&splexer->comment_rules);

    *splexer = (Splexer) {0};
}
