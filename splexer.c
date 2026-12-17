#include "splexer.h"
#include <ctype.h>
#include <stddef.h>

bool splexer_char_is_valid_id(char c) {
    if (isalnum(c) || c == '_') {
        return true;
    }
    return false;
}

/* Takes an escaped character and returns its escaped equivalent, if available.
 *
 * If the escaped character is invalid, this function returns 0. */
static inline char splexer_char_interpret_escape(char escaped_char) {
    switch (escaped_char) {
        case 'n': return '\n';  // Newline
        case 't': return '\t';  // Horizontal tab
        case 'r': return '\r';  // Carriage return
        case 'b': return '\b';  // Backspace
        case 'a': return '\a';  // Alert/Bell
        case 'f': return '\f';  // Form feed
        case 'v': return '\v';  // Vertical tab
        case '\\': return '\\'; // Literal backslash
        case '\'': return '\''; // Single quote
        case '\"': return '\"'; // Double quote
        case '?': return '\?';  // Question mark
        default: return 0;
    }
}

int splexer_init(Splexer *splexer, const char *path) {
    if (!splexer) {
        return 1;
    }

    FILE *f = fopen(path, "rb");
    if (!f) {
        return 1;
    }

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
                sp_ht_insert(&splexer->tok_table, sp_cstr_slice(SPLEXER_TOKEN_REGISTRY[i]), i);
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
            // TODO: reimplement escape codes support with string view
            // if (splexer->tok.str.ptr[splexer->tok.str.count - 1] == '\\') {
            //     char escaped;
            //     if ((escaped = splexer_char_interpret_escape(*c))) {
            //         splexer->tok.str.ptr[splexer->tok.str.count - 1] = escaped;
            //         return SPLEXER_APPEND_CONTINUE;
            //     }
            // }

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

                if (splexer->tok.sv.ptr[splexer->tok.sv.count - 1] != '\\') {
                    return SPLEXER_APPEND_CONSUME;
                }
            }

            break;
        case SPLEXER_TOK_Period:
            if (isdigit(*c) || tolower(*c) == 'f' || tolower(*c) == 'l') {
                splexer->tok.type = SPLEXER_TOK_FloatLiteral;
                break;
            }
            goto def; // we go to default generic operator handling
        case SPLEXER_TOK_Unknown:
            if (splexer->tok.sv.count == 0) {
                if (isdigit(*c)) {
                    splexer->tok.type = SPLEXER_TOK_IntLiteral;
                    break;
                }
                switch (*c) {
                    case '\"':
                        splexer->tok.type = SPLEXER_TOK_DQStringLiteral;
                        return SPLEXER_APPEND_CONSUME; // consume the quote
                    case '\'':
                        splexer->tok.type = SPLEXER_TOK_SQStringLiteral;
                        return SPLEXER_APPEND_CONSUME;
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

            goto def;
        default:
        def:
            if (splexer_char_is_valid_id(*c)) {
                return SPLEXER_APPEND_REJECT;
            }
            if (splexer->tok.sv.count > 0 && (*c == ';' || *c == '\n')) {
                return SPLEXER_APPEND_REJECT;
            }

            splexer_token_extend(splexer, c);

            sp_ht_node_t(&splexer->tok_table) *query = NULL;
            sp_ht_get(&splexer->tok_table, splexer->tok.sv, &query);
            if (query) {
                splexer->tok.type = query->value;
            }
            return SPLEXER_APPEND_CONTINUE;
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
    sp_ht_node_t(&splexer->tok_table) *tok_query = NULL;
    Splexer_Append_Code tok_status;

    Splexer_Comment_Rule *curr_rule = NULL;

    for (; splexer->file_idx < splexer->file.count; ++splexer->file_idx) {
        switch (splexer->state) {
            case SPLEXER_STATE_IDLE:
                if (isspace(splexer->file.data[splexer->file_idx])) {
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
                    splexer->file_idx += curr_rule->start_pattern.count - 1; // for loop increments 1
                    break;
                }

                if (!curr_rule) {
                    splexer->state = SPLEXER_STATE_TOKENIZE;
                    if (splexer_token_append(splexer, splexer->file.data + splexer->file_idx) == SPLEXER_APPEND_ERROR) {
                        return SPLEXER_ERROR;
                    }
                }
                break;
            case SPLEXER_STATE_TOKENIZE:
                tok_status = splexer_token_append(splexer, splexer->file.data + splexer->file_idx);
                switch (tok_status) {
                    case SPLEXER_APPEND_REJECT:
                        goto lex;
                    case SPLEXER_APPEND_CONTINUE:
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
                    continue;
                }
                splexer->state = SPLEXER_STATE_IDLE;
                curr_rule = NULL;
                break;
            case SPLEXER_STATE_MULTICOMMENT:
                if (curr_rule->end_pattern.count > splexer->file.count - splexer->file_idx) {
                    continue;
                }

                Sp_String_View file_sv = {
                    .ptr = splexer->file.data + splexer->file_idx,
                    .count = curr_rule->end_pattern.count,
                };

                if (!sp_sv_eq(&file_sv, &curr_rule->end_pattern)) {
                    continue;
                }

                splexer->state = SPLEXER_STATE_IDLE;
                splexer->file_idx += curr_rule->end_pattern.count - 1; // for loop increments 1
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

    if (!splexer->tok.sv.ptr) {
        goto done;
    }

lex:
    switch (splexer->tok.type) {
        case SPLEXER_TOK_Unknown:
        case SPLEXER_TOK_ID:
        case SPLEXER_TOK_DQStringLiteral:
        case SPLEXER_TOK_SQStringLiteral:
            sp_da_push(&splexer->tokens, splexer->tok);
            goto done;
            // token.type = SPLEXER_TOK_ID;
            // sp_sb_appendf(&token.sb, "%s", splexer->tok.sb.data);
            // sp_da_push(&splexer->tokens, token);
            // goto done;
        case SPLEXER_TOK_IntLiteral:
            splexer->tok.int_lit.value = strtol(splexer->tok.sv.ptr, NULL, 10);
            sp_da_push(&splexer->tokens, splexer->tok);
            goto done;
        case SPLEXER_TOK_FloatLiteral:
            splexer->tok.float_lit.value = strtof(splexer->tok.sv.ptr, NULL);
            sp_da_push(&splexer->tokens, splexer->tok);
            goto done;
        default:
            while (splexer->tok.sv.count) {
                sp_ht_get(&splexer->tok_table, splexer->tok.sv, &tok_query);
                if (tok_query) {
                    sp_da_push(&splexer->tokens, splexer->tok);
                    goto done;
                } else {
                    /* If the current token is NOT found, we pop one character off the end and attempt again */
                    --splexer->tok.sv.count;
                    --splexer->file_idx;
                }
            }

            /* The operator does not exist */
            sp_log(SP_ERROR, "splexer_tokenize could not find any matching operator! Terminating...");
            splexer->state = SPLEXER_STATE_TERMINATE;
            return SPLEXER_ERROR;
    }

done:
    splexer_token_clear(splexer);
    splexer->state = splexer->file_idx >= splexer->file.count ? SPLEXER_STATE_TERMINATE : SPLEXER_STATE_IDLE;
    return splexer->file_idx >= splexer->file.count ? SPLEXER_EOF : SPLEXER_OK;
}

void splexer_destroy(Splexer *splexer) {
    sp_da_free(&splexer->file);
    sp_da_free(&splexer->eols);

    sp_ht_free(&splexer->tok_table);

    sp_da_free(&splexer->tokens);

    sp_da_free(&splexer->comment_rules);
}
