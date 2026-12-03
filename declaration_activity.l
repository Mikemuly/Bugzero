%option noyywrap yylineno nodefault

%{
#include <stdio.h>

enum {
    TOK_TYPE_INT = 256,
    TOK_TYPE_FLOAT,
    TOK_IDENTIFIER,
    TOK_INTEGER,
    TOK_ASSIGN,
    TOK_SEMICOLON,
    TOK_PLUS,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_ERROR
};

static const char *token_name(int token)
{
    switch (token) {
        case TOK_TYPE_INT: return "TYPE_INT";
        case TOK_TYPE_FLOAT: return "TYPE_FLOAT";
        case TOK_IDENTIFIER: return "IDENTIFIER";
        case TOK_INTEGER: return "INTEGER";
        case TOK_ASSIGN: return "ASSIGN";
        case TOK_SEMICOLON: return "SEMICOLON";
        case TOK_PLUS: return "PLUS";
        case TOK_LPAREN: return "LPAREN";
        case TOK_RPAREN: return "RPAREN";
        default: return "UNKNOWN";
    }
}
%}

ID_START    [A-Za-z_]
ID_CONT     [A-Za-z0-9_]
IDENTIFIER  {ID_START}{ID_CONT}*
DIGIT       [0-9]
INTEGER     {DIGIT}+

%%

[ \t\r\n]+       ;

"int"            { return TOK_TYPE_INT; }
"float"          { return TOK_TYPE_FLOAT; }
{IDENTIFIER}     { return TOK_IDENTIFIER; }
{INTEGER}        { return TOK_INTEGER; }

"="              { return TOK_ASSIGN; }
";"              { return TOK_SEMICOLON; }
"+"              { return TOK_PLUS; }
"("              { return TOK_LPAREN; }
")"              { return TOK_RPAREN; }

.                {
                    fprintf(stderr, "line %d: lexical error: unexpected character '%s'\n",
                            yylineno, yytext);
                    return TOK_ERROR;
                }

%%

int main(void)
{
    int token;
    while ((token = yylex()) != 0) {
        if (token == TOK_ERROR) return 1;
        printf("%-12s %s\n", token_name(token), yytext);
    }
    return 0;
}
