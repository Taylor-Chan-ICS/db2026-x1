/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Bison interface for Yacc-like parsers in C

   Copyright (C) 1984, 1989-1990, 2000-2015, 2018-2021 Free Software Foundation,
   Inc.

   This program is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   This program is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.  */

/* As a special exception, you may create a larger work that contains
   part or all of the Bison parser skeleton and distribute that work
   under terms of your choice, so long as that work isn't itself a
   parser generator using the skeleton or a modified version thereof
   as a parser skeleton.  Alternatively, if you modify or redistribute
   the parser skeleton itself, you may (at your option) remove this
   special exception, which will cause the skeleton and the resulting
   Bison output files to be licensed under the GNU General Public
   License without this special exception.

   This special exception was added by the Free Software Foundation in
   version 2.2 of Bison.  */

/* DO NOT RELY ON FEATURES THAT ARE NOT DOCUMENTED in the manual,
   especially those whose name start with YY_ or yy_.  They are
   private implementation details that can be changed or removed.  */

#ifndef YY_YY_MNT_D_DB2026_X1_SRC_PARSER_YACC_TAB_H_INCLUDED
# define YY_YY_MNT_D_DB2026_X1_SRC_PARSER_YACC_TAB_H_INCLUDED
/* Debug traces.  */
#ifndef YYDEBUG
# define YYDEBUG 0
#endif
#if YYDEBUG
extern int yydebug;
#endif

/* Token kinds.  */
#ifndef YYTOKENTYPE
# define YYTOKENTYPE
  enum yytokentype
  {
    YYEMPTY = -2,
    YYEOF = 0,                     /* "end of file"  */
    YYerror = 256,                 /* error  */
    YYUNDEF = 257,                 /* "invalid token"  */
    SHOW = 258,                    /* SHOW  */
    TABLES = 259,                  /* TABLES  */
    CREATE = 260,                  /* CREATE  */
    TABLE = 261,                   /* TABLE  */
    DROP = 262,                    /* DROP  */
    DESC = 263,                    /* DESC  */
    INSERT = 264,                  /* INSERT  */
    INTO = 265,                    /* INTO  */
    VALUES = 266,                  /* VALUES  */
    DELETE = 267,                  /* DELETE  */
    FROM = 268,                    /* FROM  */
    AS = 269,                      /* AS  */
    COUNT = 270,                   /* COUNT  */
    DISTINCT = 271,                /* DISTINCT  */
    MAX = 272,                     /* MAX  */
    MIN = 273,                     /* MIN  */
    SUM = 274,                     /* SUM  */
    AVG = 275,                     /* AVG  */
    GROUP = 276,                   /* GROUP  */
    HAVING = 277,                  /* HAVING  */
    LIMIT = 278,                   /* LIMIT  */
    UNION = 279,                   /* UNION  */
    ASC = 280,                     /* ASC  */
    ORDER = 281,                   /* ORDER  */
    BY = 282,                      /* BY  */
    STATIC_CHECKPOINT = 283,       /* STATIC_CHECKPOINT  */
    LOAD = 284,                    /* LOAD  */
    OUTPUT_FILE = 285,             /* OUTPUT_FILE  */
    WHERE = 286,                   /* WHERE  */
    UPDATE = 287,                  /* UPDATE  */
    SET = 288,                     /* SET  */
    SELECT = 289,                  /* SELECT  */
    INT = 290,                     /* INT  */
    CHAR = 291,                    /* CHAR  */
    FLOAT = 292,                   /* FLOAT  */
    INDEX = 293,                   /* INDEX  */
    AND = 294,                     /* AND  */
    JOIN = 295,                    /* JOIN  */
    ON = 296,                      /* ON  */
    EXPLAIN = 297,                 /* EXPLAIN  */
    ANALYZE = 298,                 /* ANALYZE  */
    EXIT = 299,                    /* EXIT  */
    HELP = 300,                    /* HELP  */
    TXN_BEGIN = 301,               /* TXN_BEGIN  */
    TXN_COMMIT = 302,              /* TXN_COMMIT  */
    TXN_ABORT = 303,               /* TXN_ABORT  */
    TXN_ROLLBACK = 304,            /* TXN_ROLLBACK  */
    ORDER_BY = 305,                /* ORDER_BY  */
    ENABLE_NESTLOOP = 306,         /* ENABLE_NESTLOOP  */
    ENABLE_SORTMERGE = 307,        /* ENABLE_SORTMERGE  */
    TRANSACTION = 308,             /* TRANSACTION  */
    ISOLATION = 309,               /* ISOLATION  */
    LEVEL = 310,                   /* LEVEL  */
    SNAPSHOT = 311,                /* SNAPSHOT  */
    SERIALIZABLE = 312,            /* SERIALIZABLE  */
    LEQ = 313,                     /* LEQ  */
    NEQ = 314,                     /* NEQ  */
    GEQ = 315,                     /* GEQ  */
    T_EOF = 316,                   /* T_EOF  */
    IDENTIFIER = 317,              /* IDENTIFIER  */
    VALUE_STRING = 318,            /* VALUE_STRING  */
    PATH = 319,                    /* PATH  */
    VALUE_INT = 320,               /* VALUE_INT  */
    VALUE_FLOAT = 321,             /* VALUE_FLOAT  */
    VALUE_BOOL = 322               /* VALUE_BOOL  */
  };
  typedef enum yytokentype yytoken_kind_t;
#endif

/* Value type.  */

/* Location type.  */
#if ! defined YYLTYPE && ! defined YYLTYPE_IS_DECLARED
typedef struct YYLTYPE YYLTYPE;
struct YYLTYPE
{
  int first_line;
  int first_column;
  int last_line;
  int last_column;
};
# define YYLTYPE_IS_DECLARED 1
# define YYLTYPE_IS_TRIVIAL 1
#endif




int yyparse (void);


#endif /* !YY_YY_MNT_D_DB2026_X1_SRC_PARSER_YACC_TAB_H_INCLUDED  */
