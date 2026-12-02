%option noyywrap nodefault yylineno
%x COMMENT

%{
#include "lang.h"
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Token lexer_token;
bool lexer_failed = false;
static int comment_start_line = 1;

#define TOKEN(kind_) do { \
    lexer_token.kind = (kind_); \
    lexer_token.line = yylineno; \
    lexer_token.text[0] = '\0'; \
    lexer_token.integer = 0; \
    return (kind_); \
} while (0)

static int lexical_error(const char *message)
{
    fprintf(stderr, "%s:%d: lexical error: %s\n", source_path, yylineno, message);
    lexer_failed = true;
    lexer_token.kind = TOK_ERROR;
    lexer_token.line = yylineno;
    return TOK_ERROR;
}
%}

DIGIT       [0-9]
IDENT_START [A-Za-z_]
IDENT_CONT  [A-Za-z0-9_]
IDENT       {IDENT_START}{IDENT_CONT}*
INTEGER     {DIGIT}+

%%

[ \t\r\f\v]+          ;
\n                      ;
"//"[^\n]*              ;
"/*"                    { comment_start_line = yylineno; BEGIN(COMMENT); }
<COMMENT>"*/"           { BEGIN(INITIAL); }
<COMMENT>\n              ;
<COMMENT>.               ;
<COMMENT><<EOF>>         {
                            fprintf(stderr, "%s:%d: lexical error: unterminated block comment\n",
                                    source_path, comment_start_line);
                            lexer_failed = true;
                            lexer_token.kind = TOK_ERROR;
                            lexer_token.line = comment_start_line;
                            return TOK_ERROR;
                        }

"let"                   { TOKEN(TOK_LET); }
"print"                 { TOKEN(TOK_PRINT); }
"if"                    { TOKEN(TOK_IF); }
"else"                  { TOKEN(TOK_ELSE); }
"while"                 { TOKEN(TOK_WHILE); }
"true"                  { TOKEN(TOK_TRUE); }
"false"                 { TOKEN(TOK_FALSE); }

{INTEGER}               {
                            char *end = NULL;
                            errno = 0;
                            long long value = strtoll(yytext, &end, 10);
                            if (errno == ERANGE || end == yytext || *end != '\0'
                                || value > INT64_MAX || value < INT64_MIN) {
                                return lexical_error("integer literal is outside the signed 64-bit range");
                            }
                            lexer_token.kind = TOK_INTEGER;
                            lexer_token.line = yylineno;
                            lexer_token.integer = (int64_t)value;
                            lexer_token.text[0] = '\0';
                            return TOK_INTEGER;
                        }
{IDENT}                 {
                            size_t length = (size_t)yyleng;
                            if (length > BUGZERO_IDENTIFIER_MAX) {
                                return lexical_error("identifier is longer than 63 characters");
                            }
                            lexer_token.kind = TOK_IDENTIFIER;
                            lexer_token.line = yylineno;
                            lexer_token.integer = 0;
                            memcpy(lexer_token.text, yytext, length);
                            lexer_token.text[length] = '\0';
                            return TOK_IDENTIFIER;
                        }

"=="                    { TOKEN(TOK_EQUAL_EQUAL); }
"!="                    { TOKEN(TOK_BANG_EQUAL); }
"<="                    { TOKEN(TOK_LESS_EQUAL); }
">="                    { TOKEN(TOK_GREATER_EQUAL); }
"="                     { TOKEN(TOK_ASSIGN); }
"<"                     { TOKEN(TOK_LESS); }
">"                     { TOKEN(TOK_GREATER); }
"+"                     { TOKEN(TOK_PLUS); }
"-"                     { TOKEN(TOK_MINUS); }
"*"                     { TOKEN(TOK_STAR); }
"/"                     { TOKEN(TOK_SLASH); }
"%"                     { TOKEN(TOK_PERCENT); }
"!"                     { TOKEN(TOK_BANG); }
"("                     { TOKEN(TOK_LPAREN); }
")"                     { TOKEN(TOK_RPAREN); }
"{"                     { TOKEN(TOK_LBRACE); }
"}"                     { TOKEN(TOK_RBRACE); }
";"                     { TOKEN(TOK_SEMICOLON); }

.                       {
                            char message[96];
                            snprintf(message, sizeof message, "unexpected character '%s'", yytext);
                            return lexical_error(message);
                        }

<<EOF>>                 {
                            lexer_token.kind = TOK_EOF;
                            lexer_token.line = yylineno;
                            lexer_token.text[0] = '\0';
                            lexer_token.integer = 0;
                            return TOK_EOF;
                        }

%%
