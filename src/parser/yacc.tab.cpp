/* A Bison parser, made by GNU Bison 3.8.2.  */

/* Bison implementation for Yacc-like parsers in C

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

/* C LALR(1) parser skeleton written by Richard Stallman, by
   simplifying the original so-called "semantic" parser.  */

/* DO NOT RELY ON FEATURES THAT ARE NOT DOCUMENTED in the manual,
   especially those whose name start with YY_ or yy_.  They are
   private implementation details that can be changed or removed.  */

/* All symbols defined below should begin with yy or YY, to avoid
   infringing on user name space.  This should be done even for local
   variables, as they might otherwise be expanded by user macros.
   There are some unavoidable exceptions within include files to
   define necessary library symbols; they are noted "INFRINGES ON
   USER NAME SPACE" below.  */

/* Identify Bison output, and Bison version.  */
#define YYBISON 30802

/* Bison version string.  */
#define YYBISON_VERSION "3.8.2"

/* Skeleton name.  */
#define YYSKELETON_NAME "yacc.c"

/* Pure parsers.  */
#define YYPURE 2

/* Push parsers.  */
#define YYPUSH 0

/* Pull parsers.  */
#define YYPULL 1




/* First part of user prologue.  */
#line 1 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"

#include "ast.h"
#include "yacc.tab.h"
#include <iostream>
#include <memory>

int yylex(YYSTYPE *yylval, YYLTYPE *yylloc);

void yyerror(YYLTYPE *locp, const char* s) {
    std::cerr << "Parser Error at line " << locp->first_line << " column " << locp->first_column << ": " << s << std::endl;
}

using namespace ast;

#line 86 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"

# ifndef YY_CAST
#  ifdef __cplusplus
#   define YY_CAST(Type, Val) static_cast<Type> (Val)
#   define YY_REINTERPRET_CAST(Type, Val) reinterpret_cast<Type> (Val)
#  else
#   define YY_CAST(Type, Val) ((Type) (Val))
#   define YY_REINTERPRET_CAST(Type, Val) ((Type) (Val))
#  endif
# endif
# ifndef YY_NULLPTR
#  if defined __cplusplus
#   if 201103L <= __cplusplus
#    define YY_NULLPTR nullptr
#   else
#    define YY_NULLPTR 0
#   endif
#  else
#   define YY_NULLPTR ((void*)0)
#  endif
# endif

#include "yacc.tab.h"
/* Symbol kind.  */
enum yysymbol_kind_t
{
  YYSYMBOL_YYEMPTY = -2,
  YYSYMBOL_YYEOF = 0,                      /* "end of file"  */
  YYSYMBOL_YYerror = 1,                    /* error  */
  YYSYMBOL_YYUNDEF = 2,                    /* "invalid token"  */
  YYSYMBOL_SHOW = 3,                       /* SHOW  */
  YYSYMBOL_TABLES = 4,                     /* TABLES  */
  YYSYMBOL_CREATE = 5,                     /* CREATE  */
  YYSYMBOL_TABLE = 6,                      /* TABLE  */
  YYSYMBOL_DROP = 7,                       /* DROP  */
  YYSYMBOL_DESC = 8,                       /* DESC  */
  YYSYMBOL_INSERT = 9,                     /* INSERT  */
  YYSYMBOL_INTO = 10,                      /* INTO  */
  YYSYMBOL_VALUES = 11,                    /* VALUES  */
  YYSYMBOL_DELETE = 12,                    /* DELETE  */
  YYSYMBOL_FROM = 13,                      /* FROM  */
  YYSYMBOL_AS = 14,                        /* AS  */
  YYSYMBOL_COUNT = 15,                     /* COUNT  */
  YYSYMBOL_DISTINCT = 16,                  /* DISTINCT  */
  YYSYMBOL_MAX = 17,                       /* MAX  */
  YYSYMBOL_MIN = 18,                       /* MIN  */
  YYSYMBOL_SUM = 19,                       /* SUM  */
  YYSYMBOL_AVG = 20,                       /* AVG  */
  YYSYMBOL_GROUP = 21,                     /* GROUP  */
  YYSYMBOL_HAVING = 22,                    /* HAVING  */
  YYSYMBOL_LIMIT = 23,                     /* LIMIT  */
  YYSYMBOL_UNION = 24,                     /* UNION  */
  YYSYMBOL_ASC = 25,                       /* ASC  */
  YYSYMBOL_ORDER = 26,                     /* ORDER  */
  YYSYMBOL_BY = 27,                        /* BY  */
  YYSYMBOL_STATIC_CHECKPOINT = 28,         /* STATIC_CHECKPOINT  */
  YYSYMBOL_LOAD = 29,                      /* LOAD  */
  YYSYMBOL_OUTPUT_FILE = 30,               /* OUTPUT_FILE  */
  YYSYMBOL_WHERE = 31,                     /* WHERE  */
  YYSYMBOL_UPDATE = 32,                    /* UPDATE  */
  YYSYMBOL_SET = 33,                       /* SET  */
  YYSYMBOL_SELECT = 34,                    /* SELECT  */
  YYSYMBOL_INT = 35,                       /* INT  */
  YYSYMBOL_CHAR = 36,                      /* CHAR  */
  YYSYMBOL_FLOAT = 37,                     /* FLOAT  */
  YYSYMBOL_INDEX = 38,                     /* INDEX  */
  YYSYMBOL_AND = 39,                       /* AND  */
  YYSYMBOL_JOIN = 40,                      /* JOIN  */
  YYSYMBOL_ON = 41,                        /* ON  */
  YYSYMBOL_EXPLAIN = 42,                   /* EXPLAIN  */
  YYSYMBOL_ANALYZE = 43,                   /* ANALYZE  */
  YYSYMBOL_EXIT = 44,                      /* EXIT  */
  YYSYMBOL_HELP = 45,                      /* HELP  */
  YYSYMBOL_TXN_BEGIN = 46,                 /* TXN_BEGIN  */
  YYSYMBOL_TXN_COMMIT = 47,                /* TXN_COMMIT  */
  YYSYMBOL_TXN_ABORT = 48,                 /* TXN_ABORT  */
  YYSYMBOL_TXN_ROLLBACK = 49,              /* TXN_ROLLBACK  */
  YYSYMBOL_ORDER_BY = 50,                  /* ORDER_BY  */
  YYSYMBOL_ENABLE_NESTLOOP = 51,           /* ENABLE_NESTLOOP  */
  YYSYMBOL_ENABLE_SORTMERGE = 52,          /* ENABLE_SORTMERGE  */
  YYSYMBOL_TRANSACTION = 53,               /* TRANSACTION  */
  YYSYMBOL_ISOLATION = 54,                 /* ISOLATION  */
  YYSYMBOL_LEVEL = 55,                     /* LEVEL  */
  YYSYMBOL_SNAPSHOT = 56,                  /* SNAPSHOT  */
  YYSYMBOL_SERIALIZABLE = 57,              /* SERIALIZABLE  */
  YYSYMBOL_LEQ = 58,                       /* LEQ  */
  YYSYMBOL_NEQ = 59,                       /* NEQ  */
  YYSYMBOL_GEQ = 60,                       /* GEQ  */
  YYSYMBOL_T_EOF = 61,                     /* T_EOF  */
  YYSYMBOL_IDENTIFIER = 62,                /* IDENTIFIER  */
  YYSYMBOL_VALUE_STRING = 63,              /* VALUE_STRING  */
  YYSYMBOL_PATH = 64,                      /* PATH  */
  YYSYMBOL_VALUE_INT = 65,                 /* VALUE_INT  */
  YYSYMBOL_VALUE_FLOAT = 66,               /* VALUE_FLOAT  */
  YYSYMBOL_VALUE_BOOL = 67,                /* VALUE_BOOL  */
  YYSYMBOL_68_ = 68,                       /* ';'  */
  YYSYMBOL_69_ = 69,                       /* '='  */
  YYSYMBOL_70_ = 70,                       /* '('  */
  YYSYMBOL_71_ = 71,                       /* ')'  */
  YYSYMBOL_72_ = 72,                       /* ','  */
  YYSYMBOL_73_ = 73,                       /* '.'  */
  YYSYMBOL_74_ = 74,                       /* '<'  */
  YYSYMBOL_75_ = 75,                       /* '>'  */
  YYSYMBOL_76_ = 76,                       /* '*'  */
  YYSYMBOL_77_ = 77,                       /* '+'  */
  YYSYMBOL_78_ = 78,                       /* '-'  */
  YYSYMBOL_YYACCEPT = 79,                  /* $accept  */
  YYSYMBOL_start = 80,                     /* start  */
  YYSYMBOL_stmt = 81,                      /* stmt  */
  YYSYMBOL_txnStmt = 82,                   /* txnStmt  */
  YYSYMBOL_dbStmt = 83,                    /* dbStmt  */
  YYSYMBOL_setStmt = 84,                   /* setStmt  */
  YYSYMBOL_ddl = 85,                       /* ddl  */
  YYSYMBOL_dml = 86,                       /* dml  */
  YYSYMBOL_selectStmt = 87,                /* selectStmt  */
  YYSYMBOL_simpleSelectStmt = 88,          /* simpleSelectStmt  */
  YYSYMBOL_union_stmt = 89,                /* union_stmt  */
  YYSYMBOL_union_branches = 90,            /* union_branches  */
  YYSYMBOL_fieldList = 91,                 /* fieldList  */
  YYSYMBOL_colNameList = 92,               /* colNameList  */
  YYSYMBOL_field = 93,                     /* field  */
  YYSYMBOL_type = 94,                      /* type  */
  YYSYMBOL_valueList = 95,                 /* valueList  */
  YYSYMBOL_value = 96,                     /* value  */
  YYSYMBOL_condition = 97,                 /* condition  */
  YYSYMBOL_optWhereClause = 98,            /* optWhereClause  */
  YYSYMBOL_whereClause = 99,               /* whereClause  */
  YYSYMBOL_col = 100,                      /* col  */
  YYSYMBOL_op = 101,                       /* op  */
  YYSYMBOL_expr = 102,                     /* expr  */
  YYSYMBOL_aggExpr = 103,                  /* aggExpr  */
  YYSYMBOL_setClauses = 104,               /* setClauses  */
  YYSYMBOL_setClause = 105,                /* setClause  */
  YYSYMBOL_select_list = 106,              /* select_list  */
  YYSYMBOL_select_item = 107,              /* select_item  */
  YYSYMBOL_select_expr = 108,              /* select_expr  */
  YYSYMBOL_tableList = 109,                /* tableList  */
  YYSYMBOL_tableRef = 110,                 /* tableRef  */
  YYSYMBOL_opt_order_clause = 111,         /* opt_order_clause  */
  YYSYMBOL_order_clauses = 112,            /* order_clauses  */
  YYSYMBOL_order_clause = 113,             /* order_clause  */
  YYSYMBOL_opt_asc_desc = 114,             /* opt_asc_desc  */
  YYSYMBOL_opt_group_clause = 115,         /* opt_group_clause  */
  YYSYMBOL_group_clause = 116,             /* group_clause  */
  YYSYMBOL_opt_having_clause = 117,        /* opt_having_clause  */
  YYSYMBOL_having_clause = 118,            /* having_clause  */
  YYSYMBOL_opt_limit_clause = 119,         /* opt_limit_clause  */
  YYSYMBOL_set_knob_type = 120,            /* set_knob_type  */
  YYSYMBOL_tbName = 121,                   /* tbName  */
  YYSYMBOL_colName = 122                   /* colName  */
};
typedef enum yysymbol_kind_t yysymbol_kind_t;




#ifdef short
# undef short
#endif

/* On compilers that do not define __PTRDIFF_MAX__ etc., make sure
   <limits.h> and (if available) <stdint.h> are included
   so that the code can choose integer types of a good width.  */

#ifndef __PTRDIFF_MAX__
# include <limits.h> /* INFRINGES ON USER NAME SPACE */
# if defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stdint.h> /* INFRINGES ON USER NAME SPACE */
#  define YY_STDINT_H
# endif
#endif

/* Narrow types that promote to a signed type and that can represent a
   signed or unsigned integer of at least N bits.  In tables they can
   save space and decrease cache pressure.  Promoting to a signed type
   helps avoid bugs in integer arithmetic.  */

#ifdef __INT_LEAST8_MAX__
typedef __INT_LEAST8_TYPE__ yytype_int8;
#elif defined YY_STDINT_H
typedef int_least8_t yytype_int8;
#else
typedef signed char yytype_int8;
#endif

#ifdef __INT_LEAST16_MAX__
typedef __INT_LEAST16_TYPE__ yytype_int16;
#elif defined YY_STDINT_H
typedef int_least16_t yytype_int16;
#else
typedef short yytype_int16;
#endif

/* Work around bug in HP-UX 11.23, which defines these macros
   incorrectly for preprocessor constants.  This workaround can likely
   be removed in 2023, as HPE has promised support for HP-UX 11.23
   (aka HP-UX 11i v2) only through the end of 2022; see Table 2 of
   <https://h20195.www2.hpe.com/V2/getpdf.aspx/4AA4-7673ENW.pdf>.  */
#ifdef __hpux
# undef UINT_LEAST8_MAX
# undef UINT_LEAST16_MAX
# define UINT_LEAST8_MAX 255
# define UINT_LEAST16_MAX 65535
#endif

#if defined __UINT_LEAST8_MAX__ && __UINT_LEAST8_MAX__ <= __INT_MAX__
typedef __UINT_LEAST8_TYPE__ yytype_uint8;
#elif (!defined __UINT_LEAST8_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST8_MAX <= INT_MAX)
typedef uint_least8_t yytype_uint8;
#elif !defined __UINT_LEAST8_MAX__ && UCHAR_MAX <= INT_MAX
typedef unsigned char yytype_uint8;
#else
typedef short yytype_uint8;
#endif

#if defined __UINT_LEAST16_MAX__ && __UINT_LEAST16_MAX__ <= __INT_MAX__
typedef __UINT_LEAST16_TYPE__ yytype_uint16;
#elif (!defined __UINT_LEAST16_MAX__ && defined YY_STDINT_H \
       && UINT_LEAST16_MAX <= INT_MAX)
typedef uint_least16_t yytype_uint16;
#elif !defined __UINT_LEAST16_MAX__ && USHRT_MAX <= INT_MAX
typedef unsigned short yytype_uint16;
#else
typedef int yytype_uint16;
#endif

#ifndef YYPTRDIFF_T
# if defined __PTRDIFF_TYPE__ && defined __PTRDIFF_MAX__
#  define YYPTRDIFF_T __PTRDIFF_TYPE__
#  define YYPTRDIFF_MAXIMUM __PTRDIFF_MAX__
# elif defined PTRDIFF_MAX
#  ifndef ptrdiff_t
#   include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  endif
#  define YYPTRDIFF_T ptrdiff_t
#  define YYPTRDIFF_MAXIMUM PTRDIFF_MAX
# else
#  define YYPTRDIFF_T long
#  define YYPTRDIFF_MAXIMUM LONG_MAX
# endif
#endif

#ifndef YYSIZE_T
# ifdef __SIZE_TYPE__
#  define YYSIZE_T __SIZE_TYPE__
# elif defined size_t
#  define YYSIZE_T size_t
# elif defined __STDC_VERSION__ && 199901 <= __STDC_VERSION__
#  include <stddef.h> /* INFRINGES ON USER NAME SPACE */
#  define YYSIZE_T size_t
# else
#  define YYSIZE_T unsigned
# endif
#endif

#define YYSIZE_MAXIMUM                                  \
  YY_CAST (YYPTRDIFF_T,                                 \
           (YYPTRDIFF_MAXIMUM < YY_CAST (YYSIZE_T, -1)  \
            ? YYPTRDIFF_MAXIMUM                         \
            : YY_CAST (YYSIZE_T, -1)))

#define YYSIZEOF(X) YY_CAST (YYPTRDIFF_T, sizeof (X))


/* Stored state numbers (used for stacks). */
typedef yytype_uint8 yy_state_t;

/* State numbers in computations.  */
typedef int yy_state_fast_t;

#ifndef YY_
# if defined YYENABLE_NLS && YYENABLE_NLS
#  if ENABLE_NLS
#   include <libintl.h> /* INFRINGES ON USER NAME SPACE */
#   define YY_(Msgid) dgettext ("bison-runtime", Msgid)
#  endif
# endif
# ifndef YY_
#  define YY_(Msgid) Msgid
# endif
#endif


#ifndef YY_ATTRIBUTE_PURE
# if defined __GNUC__ && 2 < __GNUC__ + (96 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_PURE __attribute__ ((__pure__))
# else
#  define YY_ATTRIBUTE_PURE
# endif
#endif

#ifndef YY_ATTRIBUTE_UNUSED
# if defined __GNUC__ && 2 < __GNUC__ + (7 <= __GNUC_MINOR__)
#  define YY_ATTRIBUTE_UNUSED __attribute__ ((__unused__))
# else
#  define YY_ATTRIBUTE_UNUSED
# endif
#endif

/* Suppress unused-variable warnings by "using" E.  */
#if ! defined lint || defined __GNUC__
# define YY_USE(E) ((void) (E))
#else
# define YY_USE(E) /* empty */
#endif

/* Suppress an incorrect diagnostic about yylval being uninitialized.  */
#if defined __GNUC__ && ! defined __ICC && 406 <= __GNUC__ * 100 + __GNUC_MINOR__
# if __GNUC__ * 100 + __GNUC_MINOR__ < 407
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")
# else
#  define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN                           \
    _Pragma ("GCC diagnostic push")                                     \
    _Pragma ("GCC diagnostic ignored \"-Wuninitialized\"")              \
    _Pragma ("GCC diagnostic ignored \"-Wmaybe-uninitialized\"")
# endif
# define YY_IGNORE_MAYBE_UNINITIALIZED_END      \
    _Pragma ("GCC diagnostic pop")
#else
# define YY_INITIAL_VALUE(Value) Value
#endif
#ifndef YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
# define YY_IGNORE_MAYBE_UNINITIALIZED_END
#endif
#ifndef YY_INITIAL_VALUE
# define YY_INITIAL_VALUE(Value) /* Nothing. */
#endif

#if defined __cplusplus && defined __GNUC__ && ! defined __ICC && 6 <= __GNUC__
# define YY_IGNORE_USELESS_CAST_BEGIN                          \
    _Pragma ("GCC diagnostic push")                            \
    _Pragma ("GCC diagnostic ignored \"-Wuseless-cast\"")
# define YY_IGNORE_USELESS_CAST_END            \
    _Pragma ("GCC diagnostic pop")
#endif
#ifndef YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_BEGIN
# define YY_IGNORE_USELESS_CAST_END
#endif


#define YY_ASSERT(E) ((void) (0 && (E)))

#if 1

/* The parser invokes alloca or malloc; define the necessary symbols.  */

# ifdef YYSTACK_USE_ALLOCA
#  if YYSTACK_USE_ALLOCA
#   ifdef __GNUC__
#    define YYSTACK_ALLOC __builtin_alloca
#   elif defined __BUILTIN_VA_ARG_INCR
#    include <alloca.h> /* INFRINGES ON USER NAME SPACE */
#   elif defined _AIX
#    define YYSTACK_ALLOC __alloca
#   elif defined _MSC_VER
#    include <malloc.h> /* INFRINGES ON USER NAME SPACE */
#    define alloca _alloca
#   else
#    define YYSTACK_ALLOC alloca
#    if ! defined _ALLOCA_H && ! defined EXIT_SUCCESS
#     include <stdlib.h> /* INFRINGES ON USER NAME SPACE */
      /* Use EXIT_SUCCESS as a witness for stdlib.h.  */
#     ifndef EXIT_SUCCESS
#      define EXIT_SUCCESS 0
#     endif
#    endif
#   endif
#  endif
# endif

# ifdef YYSTACK_ALLOC
   /* Pacify GCC's 'empty if-body' warning.  */
#  define YYSTACK_FREE(Ptr) do { /* empty */; } while (0)
#  ifndef YYSTACK_ALLOC_MAXIMUM
    /* The OS might guarantee only one guard page at the bottom of the stack,
       and a page size can be as small as 4096 bytes.  So we cannot safely
       invoke alloca (N) if N exceeds 4096.  Use a slightly smaller number
       to allow for a few compiler-allocated temporary stack slots.  */
#   define YYSTACK_ALLOC_MAXIMUM 4032 /* reasonable circa 2006 */
#  endif
# else
#  define YYSTACK_ALLOC YYMALLOC
#  define YYSTACK_FREE YYFREE
#  ifndef YYSTACK_ALLOC_MAXIMUM
#   define YYSTACK_ALLOC_MAXIMUM YYSIZE_MAXIMUM
#  endif
#  if (defined __cplusplus && ! defined EXIT_SUCCESS \
       && ! ((defined YYMALLOC || defined malloc) \
             && (defined YYFREE || defined free)))
#   include <stdlib.h> /* INFRINGES ON USER NAME SPACE */
#   ifndef EXIT_SUCCESS
#    define EXIT_SUCCESS 0
#   endif
#  endif
#  ifndef YYMALLOC
#   define YYMALLOC malloc
#   if ! defined malloc && ! defined EXIT_SUCCESS
void *malloc (YYSIZE_T); /* INFRINGES ON USER NAME SPACE */
#   endif
#  endif
#  ifndef YYFREE
#   define YYFREE free
#   if ! defined free && ! defined EXIT_SUCCESS
void free (void *); /* INFRINGES ON USER NAME SPACE */
#   endif
#  endif
# endif
#endif /* 1 */

#if (! defined yyoverflow \
     && (! defined __cplusplus \
         || (defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL \
             && defined YYSTYPE_IS_TRIVIAL && YYSTYPE_IS_TRIVIAL)))

/* A type that is properly aligned for any stack member.  */
union yyalloc
{
  yy_state_t yyss_alloc;
  YYSTYPE yyvs_alloc;
  YYLTYPE yyls_alloc;
};

/* The size of the maximum gap between one aligned stack and the next.  */
# define YYSTACK_GAP_MAXIMUM (YYSIZEOF (union yyalloc) - 1)

/* The size of an array large to enough to hold all stacks, each with
   N elements.  */
# define YYSTACK_BYTES(N) \
     ((N) * (YYSIZEOF (yy_state_t) + YYSIZEOF (YYSTYPE) \
             + YYSIZEOF (YYLTYPE)) \
      + 2 * YYSTACK_GAP_MAXIMUM)

# define YYCOPY_NEEDED 1

/* Relocate STACK from its old location to the new one.  The
   local variables YYSIZE and YYSTACKSIZE give the old and new number of
   elements in the stack, and YYPTR gives the new location of the
   stack.  Advance YYPTR to a properly aligned location for the next
   stack.  */
# define YYSTACK_RELOCATE(Stack_alloc, Stack)                           \
    do                                                                  \
      {                                                                 \
        YYPTRDIFF_T yynewbytes;                                         \
        YYCOPY (&yyptr->Stack_alloc, Stack, yysize);                    \
        Stack = &yyptr->Stack_alloc;                                    \
        yynewbytes = yystacksize * YYSIZEOF (*Stack) + YYSTACK_GAP_MAXIMUM; \
        yyptr += yynewbytes / YYSIZEOF (*yyptr);                        \
      }                                                                 \
    while (0)

#endif

#if defined YYCOPY_NEEDED && YYCOPY_NEEDED
/* Copy COUNT objects from SRC to DST.  The source and destination do
   not overlap.  */
# ifndef YYCOPY
#  if defined __GNUC__ && 1 < __GNUC__
#   define YYCOPY(Dst, Src, Count) \
      __builtin_memcpy (Dst, Src, YY_CAST (YYSIZE_T, (Count)) * sizeof (*(Src)))
#  else
#   define YYCOPY(Dst, Src, Count)              \
      do                                        \
        {                                       \
          YYPTRDIFF_T yyi;                      \
          for (yyi = 0; yyi < (Count); yyi++)   \
            (Dst)[yyi] = (Src)[yyi];            \
        }                                       \
      while (0)
#  endif
# endif
#endif /* !YYCOPY_NEEDED */

/* YYFINAL -- State number of the termination state.  */
#define YYFINAL  61
/* YYLAST -- Last index in YYTABLE.  */
#define YYLAST   243

/* YYNTOKENS -- Number of terminals.  */
#define YYNTOKENS  79
/* YYNNTS -- Number of nonterminals.  */
#define YYNNTS  44
/* YYNRULES -- Number of rules.  */
#define YYNRULES  123
/* YYNSTATES -- Number of states.  */
#define YYNSTATES  248

/* YYMAXUTOK -- Last valid token kind.  */
#define YYMAXUTOK   322


/* YYTRANSLATE(TOKEN-NUM) -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex, with out-of-bounds checking.  */
#define YYTRANSLATE(YYX)                                \
  (0 <= (YYX) && (YYX) <= YYMAXUTOK                     \
   ? YY_CAST (yysymbol_kind_t, yytranslate[YYX])        \
   : YYSYMBOL_YYUNDEF)

/* YYTRANSLATE[TOKEN-NUM] -- Symbol number corresponding to TOKEN-NUM
   as returned by yylex.  */
static const yytype_int8 yytranslate[] =
{
       0,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
      70,    71,    76,    77,    72,    78,    73,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,    68,
      74,    69,    75,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     2,     2,     2,     2,
       2,     2,     2,     2,     2,     2,     1,     2,     3,     4,
       5,     6,     7,     8,     9,    10,    11,    12,    13,    14,
      15,    16,    17,    18,    19,    20,    21,    22,    23,    24,
      25,    26,    27,    28,    29,    30,    31,    32,    33,    34,
      35,    36,    37,    38,    39,    40,    41,    42,    43,    44,
      45,    46,    47,    48,    49,    50,    51,    52,    53,    54,
      55,    56,    57,    58,    59,    60,    61,    62,    63,    64,
      65,    66,    67
};

#if YYDEBUG
/* YYRLINE[YYN] -- Source line where rule number YYN was defined.  */
static const yytype_int16 yyrline[] =
{
       0,    67,    67,    72,    78,    83,    88,    96,    97,    98,
      99,   100,   104,   108,   112,   116,   123,   127,   134,   138,
     143,   147,   154,   158,   162,   166,   170,   174,   181,   185,
     189,   193,   197,   201,   202,   207,   212,   219,   228,   235,
     242,   250,   254,   262,   266,   274,   281,   285,   289,   296,
     300,   308,   312,   316,   320,   327,   334,   335,   342,   346,
     354,   358,   365,   369,   373,   377,   381,   385,   392,   396,
     400,   404,   408,   412,   416,   420,   424,   428,   432,   439,
     443,   451,   455,   459,   463,   472,   481,   488,   492,   500,
     504,   508,   515,   519,   523,   527,   531,   536,   542,   550,
     554,   558,   565,   569,   573,   577,   585,   592,   593,   594,
     598,   602,   606,   610,   618,   622,   626,   630,   638,   642,
     646,   647,   650,   652
};
#endif

/** Accessing symbol of state STATE.  */
#define YY_ACCESSING_SYMBOL(State) YY_CAST (yysymbol_kind_t, yystos[State])

#if 1
/* The user-facing name of the symbol whose (internal) number is
   YYSYMBOL.  No bounds checking.  */
static const char *yysymbol_name (yysymbol_kind_t yysymbol) YY_ATTRIBUTE_UNUSED;

/* YYTNAME[SYMBOL-NUM] -- String name of the symbol SYMBOL-NUM.
   First, the terminals, then, starting at YYNTOKENS, nonterminals.  */
static const char *const yytname[] =
{
  "\"end of file\"", "error", "\"invalid token\"", "SHOW", "TABLES",
  "CREATE", "TABLE", "DROP", "DESC", "INSERT", "INTO", "VALUES", "DELETE",
  "FROM", "AS", "COUNT", "DISTINCT", "MAX", "MIN", "SUM", "AVG", "GROUP",
  "HAVING", "LIMIT", "UNION", "ASC", "ORDER", "BY", "STATIC_CHECKPOINT",
  "LOAD", "OUTPUT_FILE", "WHERE", "UPDATE", "SET", "SELECT", "INT", "CHAR",
  "FLOAT", "INDEX", "AND", "JOIN", "ON", "EXPLAIN", "ANALYZE", "EXIT",
  "HELP", "TXN_BEGIN", "TXN_COMMIT", "TXN_ABORT", "TXN_ROLLBACK",
  "ORDER_BY", "ENABLE_NESTLOOP", "ENABLE_SORTMERGE", "TRANSACTION",
  "ISOLATION", "LEVEL", "SNAPSHOT", "SERIALIZABLE", "LEQ", "NEQ", "GEQ",
  "T_EOF", "IDENTIFIER", "VALUE_STRING", "PATH", "VALUE_INT",
  "VALUE_FLOAT", "VALUE_BOOL", "';'", "'='", "'('", "')'", "','", "'.'",
  "'<'", "'>'", "'*'", "'+'", "'-'", "$accept", "start", "stmt", "txnStmt",
  "dbStmt", "setStmt", "ddl", "dml", "selectStmt", "simpleSelectStmt",
  "union_stmt", "union_branches", "fieldList", "colNameList", "field",
  "type", "valueList", "value", "condition", "optWhereClause",
  "whereClause", "col", "op", "expr", "aggExpr", "setClauses", "setClause",
  "select_list", "select_item", "select_expr", "tableList", "tableRef",
  "opt_order_clause", "order_clauses", "order_clause", "opt_asc_desc",
  "opt_group_clause", "group_clause", "opt_having_clause", "having_clause",
  "opt_limit_clause", "set_knob_type", "tbName", "colName", YY_NULLPTR
};

static const char *
yysymbol_name (yysymbol_kind_t yysymbol)
{
  return yytname[yysymbol];
}
#endif

#define YYPACT_NINF (-213)

#define yypact_value_is_default(Yyn) \
  ((Yyn) == YYPACT_NINF)

#define YYTABLE_NINF (-123)

#define yytable_value_is_error(Yyn) \
  0

/* YYPACT[STATE-NUM] -- Index in YYTABLE of the portion describing
   STATE-NUM.  */
static const yytype_int16 yypact[] =
{
     124,     8,     3,     4,   -33,    37,    59,    25,   -33,    60,
      33,    64,  -213,  -213,  -213,  -213,  -213,  -213,  -213,   120,
      18,  -213,  -213,  -213,  -213,  -213,  -213,  -213,  -213,   109,
     -33,  -213,   -33,   -33,   -33,  -213,  -213,   -33,   -33,   114,
      97,    80,  -213,  -213,    94,    90,    92,    93,    95,   116,
     118,    91,  -213,  -213,  -213,    -8,  -213,    -7,   103,  -213,
     133,  -213,  -213,   -33,   119,   121,  -213,   122,   176,   159,
     -33,   131,   126,   141,   130,    -2,   136,   136,   136,   136,
     -42,    33,   131,  -213,  -213,   131,    33,  -213,  -213,   131,
     131,   131,   129,    39,  -213,  -213,    31,  -213,   134,    40,
    -213,    22,   135,   137,   138,   139,   140,   142,   133,    54,
    -213,    13,  -213,  -213,  -213,    11,    28,  -213,   106,    43,
    -213,    46,   117,  -213,  -213,  -213,  -213,  -213,  -213,   161,
    -213,    86,  -213,   131,  -213,   112,   148,  -213,   136,   143,
    -213,  -213,  -213,  -213,  -213,  -213,   180,   145,   181,   -33,
     -33,   186,   150,  -213,   -33,  -213,   131,  -213,   149,  -213,
    -213,  -213,   131,  -213,    63,  -213,    39,  -213,  -213,  -213,
    -213,  -213,  -213,    39,  -213,  -213,    74,  -213,   147,  -213,
     133,    26,   133,   179,  -213,   194,   200,  -213,  -213,   158,
    -213,  -213,   117,  -213,  -213,  -213,  -213,   117,   117,   153,
    -213,   -33,   159,  -213,    39,   136,    39,   199,   155,  -213,
    -213,  -213,  -213,   159,   186,   161,  -213,   156,  -213,   188,
     202,   207,  -213,   186,   200,   136,    39,   136,   166,  -213,
     200,   199,  -213,  -213,    10,   160,  -213,  -213,   199,   207,
    -213,  -213,  -213,   136,   207,  -213,  -213,  -213
};

/* YYDEFACT[STATE-NUM] -- Default reduction number in state STATE-NUM.
   Performed when YYTABLE does not specify something else to do.  Zero
   means the default is an error.  */
static const yytype_int8 yydefact[] =
{
       0,     0,     0,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     5,     4,    12,    13,    14,    15,     6,     0,
       0,    10,     7,    11,     8,     9,    32,    33,    16,     0,
       0,    26,     0,     0,     0,   122,    24,     0,     0,     0,
       0,     0,   120,   121,     0,     0,     0,     0,     0,     0,
       0,   123,    92,    93,    94,     0,    87,    89,     0,    61,
       0,     1,     2,     0,     0,     0,    23,     0,     0,    56,
       0,     0,     3,     0,     0,     0,     0,     0,     0,     0,
       0,     0,     0,   123,    91,     0,     0,    36,    17,     0,
       0,     0,     0,     0,    30,    29,    56,    79,     0,     0,
      18,     0,     0,     0,     0,     0,     0,     0,     0,    56,
      95,    99,    88,    90,    60,     0,     0,    41,     0,     0,
      43,     0,     0,    53,    51,    52,    54,    68,    58,    57,
      69,     0,    70,     0,    31,     0,     0,    21,     0,     0,
      78,    71,    74,    75,    76,    77,     0,     0,    38,     0,
       0,   111,     0,   100,     0,    22,     0,    46,     0,    48,
      45,    25,     0,    27,     0,    49,     0,    66,    65,    67,
      62,    63,    64,     0,    80,    81,    82,    20,     0,    72,
       0,     0,     0,    98,    96,     0,   115,   101,    42,     0,
      44,    28,     0,    59,    55,    84,    85,     0,     0,     0,
      39,     0,    56,    40,     0,     0,     0,   103,     0,    50,
      83,    86,    73,    56,   111,    97,   112,   110,   116,   114,
       0,   119,    47,   111,   115,     0,     0,     0,     0,    37,
     115,   103,   113,   117,   109,   102,   104,   118,   103,   119,
     108,   107,   106,     0,   119,    35,   105,    34
};

/* YYPGOTO[NTERM-NUM].  */
static const yytype_int16 yypgoto[] =
{
    -213,  -213,  -213,  -213,  -213,  -213,  -213,  -213,  -213,   -59,
    -213,  -213,  -213,   144,    78,  -213,  -213,  -119,  -145,   -94,
      32,   -10,  -213,    65,    -4,  -213,   104,   154,   162,  -213,
    -213,   -12,  -212,  -213,    -1,  -213,  -201,  -213,  -207,  -213,
    -146,  -213,     0,   -46
};

/* YYDEFGOTO[NTERM-NUM].  */
static const yytype_uint8 yydefgoto[] =
{
       0,    19,    20,    21,    22,    23,    24,    25,    26,    27,
     147,   148,   116,   119,   117,   160,   164,   127,   128,    94,
     129,   130,   173,   131,   132,    96,    97,    55,    56,    57,
     109,   110,   221,   235,   236,   242,   186,   217,   207,   219,
     229,    45,    58,    59
};

/* YYTABLE[YYPACT[STATE-NUM]] -- What to do in state STATE-NUM.  If
   positive, shift that token.  If negative, reduce the rule whose
   number is the opposite.  If YYTABLE_NINF, syntax error.  */
static const yytype_int16 yytable[] =
{
      53,    87,   134,   165,    36,    80,    54,    82,    40,    30,
      33,    84,    28,   224,   101,   151,   175,   231,   240,   239,
      35,   193,   230,   238,   154,    98,   244,   152,   108,    35,
      64,    31,    65,    66,    67,   241,   113,    68,    69,   114,
     201,    32,    34,   118,   120,   120,    29,    37,    46,   146,
      47,    48,    49,    50,    46,    83,    47,    48,    49,    50,
      51,   218,    93,    88,    81,   103,   104,   105,   106,   107,
      95,    53,    38,   209,   102,   153,    53,    54,   210,   211,
     111,   233,    54,    81,    51,    93,    62,    98,    35,    39,
      41,   139,   138,   245,   149,    51,   136,   137,   247,   155,
     156,    51,   123,   133,   124,   125,   126,    60,   214,    52,
     118,    42,    43,    44,   161,   162,   190,   163,   162,   223,
      61,   200,    63,   203,    70,   176,   150,     1,   178,     2,
      71,     3,     4,     5,   191,   192,     6,   183,   184,   195,
     196,   157,   158,   159,   167,   168,   169,    72,    73,   111,
     111,   197,   198,     7,   111,   170,     8,     9,    10,    74,
     171,   172,    75,    76,  -122,    77,    11,    86,    12,    13,
      14,    15,    16,    17,    51,   123,    85,   124,   125,   126,
     123,   202,   124,   125,   126,    18,    78,    92,    79,    89,
      93,    90,    91,    83,   -19,   216,    99,   100,    51,   122,
     166,   213,   177,   135,   180,   182,   140,   185,   141,   142,
     143,   144,   187,   145,   179,   232,   181,   234,   199,   189,
     204,   205,   206,   208,   212,   220,   222,   226,   225,   227,
     228,   237,   243,   234,   188,   121,   215,   174,   194,     0,
     115,     0,   246,   112
};

static const yytype_int16 yycheck[] =
{
      10,    60,    96,   122,     4,    13,    10,    14,     8,     6,
       6,    57,     4,   214,    16,   109,   135,   224,     8,   231,
      62,   166,   223,   230,    13,    71,   238,    14,    70,    62,
      30,    28,    32,    33,    34,    25,    82,    37,    38,    85,
      14,    38,    38,    89,    90,    91,    38,    10,    15,   108,
      17,    18,    19,    20,    15,    62,    17,    18,    19,    20,
      62,   206,    31,    63,    72,    75,    76,    77,    78,    79,
      70,    81,    13,   192,    76,    62,    86,    81,   197,   198,
      80,   226,    86,    72,    62,    31,    68,   133,    62,    64,
      30,   101,    70,   239,    40,    62,    56,    57,   244,    71,
      72,    62,    63,    72,    65,    66,    67,    43,   202,    76,
     156,    51,    52,    53,    71,    72,   162,    71,    72,   213,
       0,   180,    13,   182,    10,   135,    72,     3,   138,     5,
      33,     7,     8,     9,    71,    72,    12,   149,   150,    65,
      66,    35,    36,    37,    58,    59,    60,    67,    54,   149,
     150,    77,    78,    29,   154,    69,    32,    33,    34,    69,
      74,    75,    70,    70,    73,    70,    42,    34,    44,    45,
      46,    47,    48,    49,    62,    63,    73,    65,    66,    67,
      63,   181,    65,    66,    67,    61,    70,    11,    70,    70,
      31,    70,    70,    62,    68,   205,    55,    67,    62,    70,
      39,   201,    54,    69,    24,    24,    71,    21,    71,    71,
      71,    71,    62,    71,    71,   225,    71,   227,    71,    70,
      41,    27,    22,    65,    71,    26,    71,    39,    72,    27,
      23,    65,    72,   243,   156,    91,   204,   133,   173,    -1,
      86,    -1,   243,    81
};

/* YYSTOS[STATE-NUM] -- The symbol kind of the accessing symbol of
   state STATE-NUM.  */
static const yytype_int8 yystos[] =
{
       0,     3,     5,     7,     8,     9,    12,    29,    32,    33,
      34,    42,    44,    45,    46,    47,    48,    49,    61,    80,
      81,    82,    83,    84,    85,    86,    87,    88,     4,    38,
       6,    28,    38,     6,    38,    62,   121,    10,    13,    64,
     121,    30,    51,    52,    53,   120,    15,    17,    18,    19,
      20,    62,    76,   100,   103,   106,   107,   108,   121,   122,
      43,     0,    68,    13,   121,   121,   121,   121,   121,   121,
      10,    33,    67,    54,    69,    70,    70,    70,    70,    70,
      13,    72,    14,    62,   122,    73,    34,    88,   121,    70,
      70,    70,    11,    31,    98,   121,   104,   105,   122,    55,
      67,    16,    76,   100,   100,   100,   100,   100,    70,   109,
     110,   121,   107,   122,   122,   106,    91,    93,   122,    92,
     122,    92,    70,    63,    65,    66,    67,    96,    97,    99,
     100,   102,   103,    72,    98,    69,    56,    57,    70,   100,
      71,    71,    71,    71,    71,    71,    88,    89,    90,    40,
      72,    98,    14,    62,    13,    71,    72,    35,    36,    37,
      94,    71,    72,    71,    95,    96,    39,    58,    59,    60,
      69,    74,    75,   101,   105,    96,   100,    54,   100,    71,
      24,    71,    24,   110,   110,    21,   115,    62,    93,    70,
     122,    71,    72,    97,   102,    65,    66,    77,    78,    71,
      88,    14,   121,    88,    41,    27,    22,   117,    65,    96,
      96,    96,    71,   121,    98,    99,   100,   116,    97,   118,
      26,   111,    71,    98,   115,    72,    39,    27,    23,   119,
     115,   117,   100,    97,   100,   112,   113,    65,   117,   111,
       8,    25,   114,    72,   111,   119,   113,   119
};

/* YYR1[RULE-NUM] -- Symbol kind of the left-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr1[] =
{
       0,    79,    80,    80,    80,    80,    80,    81,    81,    81,
      81,    81,    82,    82,    82,    82,    83,    83,    84,    84,
      84,    84,    85,    85,    85,    85,    85,    85,    86,    86,
      86,    86,    86,    87,    87,    87,    87,    88,    89,    90,
      90,    91,    91,    92,    92,    93,    94,    94,    94,    95,
      95,    96,    96,    96,    96,    97,    98,    98,    99,    99,
     100,   100,   101,   101,   101,   101,   101,   101,   102,   102,
     102,   103,   103,   103,   103,   103,   103,   103,   103,   104,
     104,   105,   105,   105,   105,   105,   105,   106,   106,   107,
     107,   107,   108,   108,   108,   109,   109,   109,   109,   110,
     110,   110,   111,   111,   112,   112,   113,   114,   114,   114,
     115,   115,   116,   116,   117,   117,   118,   118,   119,   119,
     120,   120,   121,   122
};

/* YYR2[RULE-NUM] -- Number of symbols on the right-hand side of rule RULE-NUM.  */
static const yytype_int8 yyr2[] =
{
       0,     2,     2,     3,     1,     1,     1,     1,     1,     1,
       1,     1,     1,     1,     1,     1,     2,     4,     4,     3,
       6,     5,     6,     3,     2,     6,     2,     6,     7,     4,
       4,     5,     1,     1,    13,    12,     3,     9,     1,     3,
       3,     1,     3,     1,     3,     2,     1,     4,     1,     1,
       3,     1,     1,     1,     1,     3,     0,     2,     1,     3,
       3,     1,     1,     1,     1,     1,     1,     1,     1,     1,
       1,     4,     5,     7,     4,     4,     4,     4,     4,     1,
       3,     3,     3,     5,     4,     4,     5,     1,     3,     1,
       3,     2,     1,     1,     1,     1,     3,     5,     3,     1,
       2,     3,     3,     0,     1,     3,     2,     1,     1,     0,
       3,     0,     1,     3,     2,     0,     1,     3,     2,     0,
       1,     1,     1,     1
};


enum { YYENOMEM = -2 };

#define yyerrok         (yyerrstatus = 0)
#define yyclearin       (yychar = YYEMPTY)

#define YYACCEPT        goto yyacceptlab
#define YYABORT         goto yyabortlab
#define YYERROR         goto yyerrorlab
#define YYNOMEM         goto yyexhaustedlab


#define YYRECOVERING()  (!!yyerrstatus)

#define YYBACKUP(Token, Value)                                    \
  do                                                              \
    if (yychar == YYEMPTY)                                        \
      {                                                           \
        yychar = (Token);                                         \
        yylval = (Value);                                         \
        YYPOPSTACK (yylen);                                       \
        yystate = *yyssp;                                         \
        goto yybackup;                                            \
      }                                                           \
    else                                                          \
      {                                                           \
        yyerror (&yylloc, YY_("syntax error: cannot back up")); \
        YYERROR;                                                  \
      }                                                           \
  while (0)

/* Backward compatibility with an undocumented macro.
   Use YYerror or YYUNDEF. */
#define YYERRCODE YYUNDEF

/* YYLLOC_DEFAULT -- Set CURRENT to span from RHS[1] to RHS[N].
   If N is 0, then set CURRENT to the empty location which ends
   the previous symbol: RHS[0] (always defined).  */

#ifndef YYLLOC_DEFAULT
# define YYLLOC_DEFAULT(Current, Rhs, N)                                \
    do                                                                  \
      if (N)                                                            \
        {                                                               \
          (Current).first_line   = YYRHSLOC (Rhs, 1).first_line;        \
          (Current).first_column = YYRHSLOC (Rhs, 1).first_column;      \
          (Current).last_line    = YYRHSLOC (Rhs, N).last_line;         \
          (Current).last_column  = YYRHSLOC (Rhs, N).last_column;       \
        }                                                               \
      else                                                              \
        {                                                               \
          (Current).first_line   = (Current).last_line   =              \
            YYRHSLOC (Rhs, 0).last_line;                                \
          (Current).first_column = (Current).last_column =              \
            YYRHSLOC (Rhs, 0).last_column;                              \
        }                                                               \
    while (0)
#endif

#define YYRHSLOC(Rhs, K) ((Rhs)[K])


/* Enable debugging if requested.  */
#if YYDEBUG

# ifndef YYFPRINTF
#  include <stdio.h> /* INFRINGES ON USER NAME SPACE */
#  define YYFPRINTF fprintf
# endif

# define YYDPRINTF(Args)                        \
do {                                            \
  if (yydebug)                                  \
    YYFPRINTF Args;                             \
} while (0)


/* YYLOCATION_PRINT -- Print the location on the stream.
   This macro was not mandated originally: define only if we know
   we won't break user code: when these are the locations we know.  */

# ifndef YYLOCATION_PRINT

#  if defined YY_LOCATION_PRINT

   /* Temporary convenience wrapper in case some people defined the
      undocumented and private YY_LOCATION_PRINT macros.  */
#   define YYLOCATION_PRINT(File, Loc)  YY_LOCATION_PRINT(File, *(Loc))

#  elif defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL

/* Print *YYLOCP on YYO.  Private, do not rely on its existence. */

YY_ATTRIBUTE_UNUSED
static int
yy_location_print_ (FILE *yyo, YYLTYPE const * const yylocp)
{
  int res = 0;
  int end_col = 0 != yylocp->last_column ? yylocp->last_column - 1 : 0;
  if (0 <= yylocp->first_line)
    {
      res += YYFPRINTF (yyo, "%d", yylocp->first_line);
      if (0 <= yylocp->first_column)
        res += YYFPRINTF (yyo, ".%d", yylocp->first_column);
    }
  if (0 <= yylocp->last_line)
    {
      if (yylocp->first_line < yylocp->last_line)
        {
          res += YYFPRINTF (yyo, "-%d", yylocp->last_line);
          if (0 <= end_col)
            res += YYFPRINTF (yyo, ".%d", end_col);
        }
      else if (0 <= end_col && yylocp->first_column < end_col)
        res += YYFPRINTF (yyo, "-%d", end_col);
    }
  return res;
}

#   define YYLOCATION_PRINT  yy_location_print_

    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT(File, Loc)  YYLOCATION_PRINT(File, &(Loc))

#  else

#   define YYLOCATION_PRINT(File, Loc) ((void) 0)
    /* Temporary convenience wrapper in case some people defined the
       undocumented and private YY_LOCATION_PRINT macros.  */
#   define YY_LOCATION_PRINT  YYLOCATION_PRINT

#  endif
# endif /* !defined YYLOCATION_PRINT */


# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)                    \
do {                                                                      \
  if (yydebug)                                                            \
    {                                                                     \
      YYFPRINTF (stderr, "%s ", Title);                                   \
      yy_symbol_print (stderr,                                            \
                  Kind, Value, Location); \
      YYFPRINTF (stderr, "\n");                                           \
    }                                                                     \
} while (0)


/*-----------------------------------.
| Print this symbol's value on YYO.  |
`-----------------------------------*/

static void
yy_symbol_value_print (FILE *yyo,
                       yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp)
{
  FILE *yyoutput = yyo;
  YY_USE (yyoutput);
  YY_USE (yylocationp);
  if (!yyvaluep)
    return;
  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  YY_USE (yykind);
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}


/*---------------------------.
| Print this symbol on YYO.  |
`---------------------------*/

static void
yy_symbol_print (FILE *yyo,
                 yysymbol_kind_t yykind, YYSTYPE const * const yyvaluep, YYLTYPE const * const yylocationp)
{
  YYFPRINTF (yyo, "%s %s (",
             yykind < YYNTOKENS ? "token" : "nterm", yysymbol_name (yykind));

  YYLOCATION_PRINT (yyo, yylocationp);
  YYFPRINTF (yyo, ": ");
  yy_symbol_value_print (yyo, yykind, yyvaluep, yylocationp);
  YYFPRINTF (yyo, ")");
}

/*------------------------------------------------------------------.
| yy_stack_print -- Print the state stack from its BOTTOM up to its |
| TOP (included).                                                   |
`------------------------------------------------------------------*/

static void
yy_stack_print (yy_state_t *yybottom, yy_state_t *yytop)
{
  YYFPRINTF (stderr, "Stack now");
  for (; yybottom <= yytop; yybottom++)
    {
      int yybot = *yybottom;
      YYFPRINTF (stderr, " %d", yybot);
    }
  YYFPRINTF (stderr, "\n");
}

# define YY_STACK_PRINT(Bottom, Top)                            \
do {                                                            \
  if (yydebug)                                                  \
    yy_stack_print ((Bottom), (Top));                           \
} while (0)


/*------------------------------------------------.
| Report that the YYRULE is going to be reduced.  |
`------------------------------------------------*/

static void
yy_reduce_print (yy_state_t *yyssp, YYSTYPE *yyvsp, YYLTYPE *yylsp,
                 int yyrule)
{
  int yylno = yyrline[yyrule];
  int yynrhs = yyr2[yyrule];
  int yyi;
  YYFPRINTF (stderr, "Reducing stack by rule %d (line %d):\n",
             yyrule - 1, yylno);
  /* The symbols being reduced.  */
  for (yyi = 0; yyi < yynrhs; yyi++)
    {
      YYFPRINTF (stderr, "   $%d = ", yyi + 1);
      yy_symbol_print (stderr,
                       YY_ACCESSING_SYMBOL (+yyssp[yyi + 1 - yynrhs]),
                       &yyvsp[(yyi + 1) - (yynrhs)],
                       &(yylsp[(yyi + 1) - (yynrhs)]));
      YYFPRINTF (stderr, "\n");
    }
}

# define YY_REDUCE_PRINT(Rule)          \
do {                                    \
  if (yydebug)                          \
    yy_reduce_print (yyssp, yyvsp, yylsp, Rule); \
} while (0)

/* Nonzero means print parse trace.  It is left uninitialized so that
   multiple parsers can coexist.  */
int yydebug;
#else /* !YYDEBUG */
# define YYDPRINTF(Args) ((void) 0)
# define YY_SYMBOL_PRINT(Title, Kind, Value, Location)
# define YY_STACK_PRINT(Bottom, Top)
# define YY_REDUCE_PRINT(Rule)
#endif /* !YYDEBUG */


/* YYINITDEPTH -- initial size of the parser's stacks.  */
#ifndef YYINITDEPTH
# define YYINITDEPTH 200
#endif

/* YYMAXDEPTH -- maximum size the stacks can grow to (effective only
   if the built-in stack extension method is used).

   Do not make this value too large; the results are undefined if
   YYSTACK_ALLOC_MAXIMUM < YYSTACK_BYTES (YYMAXDEPTH)
   evaluated with infinite-precision integer arithmetic.  */

#ifndef YYMAXDEPTH
# define YYMAXDEPTH 10000
#endif


/* Context of a parse error.  */
typedef struct
{
  yy_state_t *yyssp;
  yysymbol_kind_t yytoken;
  YYLTYPE *yylloc;
} yypcontext_t;

/* Put in YYARG at most YYARGN of the expected tokens given the
   current YYCTX, and return the number of tokens stored in YYARG.  If
   YYARG is null, return the number of expected tokens (guaranteed to
   be less than YYNTOKENS).  Return YYENOMEM on memory exhaustion.
   Return 0 if there are more than YYARGN expected tokens, yet fill
   YYARG up to YYARGN. */
static int
yypcontext_expected_tokens (const yypcontext_t *yyctx,
                            yysymbol_kind_t yyarg[], int yyargn)
{
  /* Actual size of YYARG. */
  int yycount = 0;
  int yyn = yypact[+*yyctx->yyssp];
  if (!yypact_value_is_default (yyn))
    {
      /* Start YYX at -YYN if negative to avoid negative indexes in
         YYCHECK.  In other words, skip the first -YYN actions for
         this state because they are default actions.  */
      int yyxbegin = yyn < 0 ? -yyn : 0;
      /* Stay within bounds of both yycheck and yytname.  */
      int yychecklim = YYLAST - yyn + 1;
      int yyxend = yychecklim < YYNTOKENS ? yychecklim : YYNTOKENS;
      int yyx;
      for (yyx = yyxbegin; yyx < yyxend; ++yyx)
        if (yycheck[yyx + yyn] == yyx && yyx != YYSYMBOL_YYerror
            && !yytable_value_is_error (yytable[yyx + yyn]))
          {
            if (!yyarg)
              ++yycount;
            else if (yycount == yyargn)
              return 0;
            else
              yyarg[yycount++] = YY_CAST (yysymbol_kind_t, yyx);
          }
    }
  if (yyarg && yycount == 0 && 0 < yyargn)
    yyarg[0] = YYSYMBOL_YYEMPTY;
  return yycount;
}




#ifndef yystrlen
# if defined __GLIBC__ && defined _STRING_H
#  define yystrlen(S) (YY_CAST (YYPTRDIFF_T, strlen (S)))
# else
/* Return the length of YYSTR.  */
static YYPTRDIFF_T
yystrlen (const char *yystr)
{
  YYPTRDIFF_T yylen;
  for (yylen = 0; yystr[yylen]; yylen++)
    continue;
  return yylen;
}
# endif
#endif

#ifndef yystpcpy
# if defined __GLIBC__ && defined _STRING_H && defined _GNU_SOURCE
#  define yystpcpy stpcpy
# else
/* Copy YYSRC to YYDEST, returning the address of the terminating '\0' in
   YYDEST.  */
static char *
yystpcpy (char *yydest, const char *yysrc)
{
  char *yyd = yydest;
  const char *yys = yysrc;

  while ((*yyd++ = *yys++) != '\0')
    continue;

  return yyd - 1;
}
# endif
#endif

#ifndef yytnamerr
/* Copy to YYRES the contents of YYSTR after stripping away unnecessary
   quotes and backslashes, so that it's suitable for yyerror.  The
   heuristic is that double-quoting is unnecessary unless the string
   contains an apostrophe, a comma, or backslash (other than
   backslash-backslash).  YYSTR is taken from yytname.  If YYRES is
   null, do not copy; instead, return the length of what the result
   would have been.  */
static YYPTRDIFF_T
yytnamerr (char *yyres, const char *yystr)
{
  if (*yystr == '"')
    {
      YYPTRDIFF_T yyn = 0;
      char const *yyp = yystr;
      for (;;)
        switch (*++yyp)
          {
          case '\'':
          case ',':
            goto do_not_strip_quotes;

          case '\\':
            if (*++yyp != '\\')
              goto do_not_strip_quotes;
            else
              goto append;

          append:
          default:
            if (yyres)
              yyres[yyn] = *yyp;
            yyn++;
            break;

          case '"':
            if (yyres)
              yyres[yyn] = '\0';
            return yyn;
          }
    do_not_strip_quotes: ;
    }

  if (yyres)
    return yystpcpy (yyres, yystr) - yyres;
  else
    return yystrlen (yystr);
}
#endif


static int
yy_syntax_error_arguments (const yypcontext_t *yyctx,
                           yysymbol_kind_t yyarg[], int yyargn)
{
  /* Actual size of YYARG. */
  int yycount = 0;
  /* There are many possibilities here to consider:
     - If this state is a consistent state with a default action, then
       the only way this function was invoked is if the default action
       is an error action.  In that case, don't check for expected
       tokens because there are none.
     - The only way there can be no lookahead present (in yychar) is if
       this state is a consistent state with a default action.  Thus,
       detecting the absence of a lookahead is sufficient to determine
       that there is no unexpected or expected token to report.  In that
       case, just report a simple "syntax error".
     - Don't assume there isn't a lookahead just because this state is a
       consistent state with a default action.  There might have been a
       previous inconsistent state, consistent state with a non-default
       action, or user semantic action that manipulated yychar.
     - Of course, the expected token list depends on states to have
       correct lookahead information, and it depends on the parser not
       to perform extra reductions after fetching a lookahead from the
       scanner and before detecting a syntax error.  Thus, state merging
       (from LALR or IELR) and default reductions corrupt the expected
       token list.  However, the list is correct for canonical LR with
       one exception: it will still contain any token that will not be
       accepted due to an error action in a later state.
  */
  if (yyctx->yytoken != YYSYMBOL_YYEMPTY)
    {
      int yyn;
      if (yyarg)
        yyarg[yycount] = yyctx->yytoken;
      ++yycount;
      yyn = yypcontext_expected_tokens (yyctx,
                                        yyarg ? yyarg + 1 : yyarg, yyargn - 1);
      if (yyn == YYENOMEM)
        return YYENOMEM;
      else
        yycount += yyn;
    }
  return yycount;
}

/* Copy into *YYMSG, which is of size *YYMSG_ALLOC, an error message
   about the unexpected token YYTOKEN for the state stack whose top is
   YYSSP.

   Return 0 if *YYMSG was successfully written.  Return -1 if *YYMSG is
   not large enough to hold the message.  In that case, also set
   *YYMSG_ALLOC to the required number of bytes.  Return YYENOMEM if the
   required number of bytes is too large to store.  */
static int
yysyntax_error (YYPTRDIFF_T *yymsg_alloc, char **yymsg,
                const yypcontext_t *yyctx)
{
  enum { YYARGS_MAX = 5 };
  /* Internationalized format string. */
  const char *yyformat = YY_NULLPTR;
  /* Arguments of yyformat: reported tokens (one for the "unexpected",
     one per "expected"). */
  yysymbol_kind_t yyarg[YYARGS_MAX];
  /* Cumulated lengths of YYARG.  */
  YYPTRDIFF_T yysize = 0;

  /* Actual size of YYARG. */
  int yycount = yy_syntax_error_arguments (yyctx, yyarg, YYARGS_MAX);
  if (yycount == YYENOMEM)
    return YYENOMEM;

  switch (yycount)
    {
#define YYCASE_(N, S)                       \
      case N:                               \
        yyformat = S;                       \
        break
    default: /* Avoid compiler warnings. */
      YYCASE_(0, YY_("syntax error"));
      YYCASE_(1, YY_("syntax error, unexpected %s"));
      YYCASE_(2, YY_("syntax error, unexpected %s, expecting %s"));
      YYCASE_(3, YY_("syntax error, unexpected %s, expecting %s or %s"));
      YYCASE_(4, YY_("syntax error, unexpected %s, expecting %s or %s or %s"));
      YYCASE_(5, YY_("syntax error, unexpected %s, expecting %s or %s or %s or %s"));
#undef YYCASE_
    }

  /* Compute error message size.  Don't count the "%s"s, but reserve
     room for the terminator.  */
  yysize = yystrlen (yyformat) - 2 * yycount + 1;
  {
    int yyi;
    for (yyi = 0; yyi < yycount; ++yyi)
      {
        YYPTRDIFF_T yysize1
          = yysize + yytnamerr (YY_NULLPTR, yytname[yyarg[yyi]]);
        if (yysize <= yysize1 && yysize1 <= YYSTACK_ALLOC_MAXIMUM)
          yysize = yysize1;
        else
          return YYENOMEM;
      }
  }

  if (*yymsg_alloc < yysize)
    {
      *yymsg_alloc = 2 * yysize;
      if (! (yysize <= *yymsg_alloc
             && *yymsg_alloc <= YYSTACK_ALLOC_MAXIMUM))
        *yymsg_alloc = YYSTACK_ALLOC_MAXIMUM;
      return -1;
    }

  /* Avoid sprintf, as that infringes on the user's name space.
     Don't have undefined behavior even if the translation
     produced a string with the wrong number of "%s"s.  */
  {
    char *yyp = *yymsg;
    int yyi = 0;
    while ((*yyp = *yyformat) != '\0')
      if (*yyp == '%' && yyformat[1] == 's' && yyi < yycount)
        {
          yyp += yytnamerr (yyp, yytname[yyarg[yyi++]]);
          yyformat += 2;
        }
      else
        {
          ++yyp;
          ++yyformat;
        }
  }
  return 0;
}


/*-----------------------------------------------.
| Release the memory associated to this symbol.  |
`-----------------------------------------------*/

static void
yydestruct (const char *yymsg,
            yysymbol_kind_t yykind, YYSTYPE *yyvaluep, YYLTYPE *yylocationp)
{
  YY_USE (yyvaluep);
  YY_USE (yylocationp);
  if (!yymsg)
    yymsg = "Deleting";
  YY_SYMBOL_PRINT (yymsg, yykind, yyvaluep, yylocationp);

  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  YY_USE (yykind);
  YY_IGNORE_MAYBE_UNINITIALIZED_END
}






/*----------.
| yyparse.  |
`----------*/

int
yyparse (void)
{
/* Lookahead token kind.  */
int yychar;


/* The semantic value of the lookahead symbol.  */
/* Default value used for initialization, for pacifying older GCCs
   or non-GCC compilers.  */
YY_INITIAL_VALUE (static YYSTYPE yyval_default;)
YYSTYPE yylval YY_INITIAL_VALUE (= yyval_default);

/* Location data for the lookahead symbol.  */
static YYLTYPE yyloc_default
# if defined YYLTYPE_IS_TRIVIAL && YYLTYPE_IS_TRIVIAL
  = { 1, 1, 1, 1 }
# endif
;
YYLTYPE yylloc = yyloc_default;

    /* Number of syntax errors so far.  */
    int yynerrs = 0;

    yy_state_fast_t yystate = 0;
    /* Number of tokens to shift before error messages enabled.  */
    int yyerrstatus = 0;

    /* Refer to the stacks through separate pointers, to allow yyoverflow
       to reallocate them elsewhere.  */

    /* Their size.  */
    YYPTRDIFF_T yystacksize = YYINITDEPTH;

    /* The state stack: array, bottom, top.  */
    yy_state_t yyssa[YYINITDEPTH];
    yy_state_t *yyss = yyssa;
    yy_state_t *yyssp = yyss;

    /* The semantic value stack: array, bottom, top.  */
    YYSTYPE yyvsa[YYINITDEPTH];
    YYSTYPE *yyvs = yyvsa;
    YYSTYPE *yyvsp = yyvs;

    /* The location stack: array, bottom, top.  */
    YYLTYPE yylsa[YYINITDEPTH];
    YYLTYPE *yyls = yylsa;
    YYLTYPE *yylsp = yyls;

  int yyn;
  /* The return value of yyparse.  */
  int yyresult;
  /* Lookahead symbol kind.  */
  yysymbol_kind_t yytoken = YYSYMBOL_YYEMPTY;
  /* The variables used to return semantic value and location from the
     action routines.  */
  YYSTYPE yyval;
  YYLTYPE yyloc;

  /* The locations where the error started and ended.  */
  YYLTYPE yyerror_range[3];

  /* Buffer for error messages, and its allocated size.  */
  char yymsgbuf[128];
  char *yymsg = yymsgbuf;
  YYPTRDIFF_T yymsg_alloc = sizeof yymsgbuf;

#define YYPOPSTACK(N)   (yyvsp -= (N), yyssp -= (N), yylsp -= (N))

  /* The number of symbols on the RHS of the reduced rule.
     Keep to zero when no symbol should be popped.  */
  int yylen = 0;

  YYDPRINTF ((stderr, "Starting parse\n"));

  yychar = YYEMPTY; /* Cause a token to be read.  */

  yylsp[0] = yylloc;
  goto yysetstate;


/*------------------------------------------------------------.
| yynewstate -- push a new state, which is found in yystate.  |
`------------------------------------------------------------*/
yynewstate:
  /* In all cases, when you get here, the value and location stacks
     have just been pushed.  So pushing a state here evens the stacks.  */
  yyssp++;


/*--------------------------------------------------------------------.
| yysetstate -- set current state (the top of the stack) to yystate.  |
`--------------------------------------------------------------------*/
yysetstate:
  YYDPRINTF ((stderr, "Entering state %d\n", yystate));
  YY_ASSERT (0 <= yystate && yystate < YYNSTATES);
  YY_IGNORE_USELESS_CAST_BEGIN
  *yyssp = YY_CAST (yy_state_t, yystate);
  YY_IGNORE_USELESS_CAST_END
  YY_STACK_PRINT (yyss, yyssp);

  if (yyss + yystacksize - 1 <= yyssp)
#if !defined yyoverflow && !defined YYSTACK_RELOCATE
    YYNOMEM;
#else
    {
      /* Get the current used size of the three stacks, in elements.  */
      YYPTRDIFF_T yysize = yyssp - yyss + 1;

# if defined yyoverflow
      {
        /* Give user a chance to reallocate the stack.  Use copies of
           these so that the &'s don't force the real ones into
           memory.  */
        yy_state_t *yyss1 = yyss;
        YYSTYPE *yyvs1 = yyvs;
        YYLTYPE *yyls1 = yyls;

        /* Each stack pointer address is followed by the size of the
           data in use in that stack, in bytes.  This used to be a
           conditional around just the two extra args, but that might
           be undefined if yyoverflow is a macro.  */
        yyoverflow (YY_("memory exhausted"),
                    &yyss1, yysize * YYSIZEOF (*yyssp),
                    &yyvs1, yysize * YYSIZEOF (*yyvsp),
                    &yyls1, yysize * YYSIZEOF (*yylsp),
                    &yystacksize);
        yyss = yyss1;
        yyvs = yyvs1;
        yyls = yyls1;
      }
# else /* defined YYSTACK_RELOCATE */
      /* Extend the stack our own way.  */
      if (YYMAXDEPTH <= yystacksize)
        YYNOMEM;
      yystacksize *= 2;
      if (YYMAXDEPTH < yystacksize)
        yystacksize = YYMAXDEPTH;

      {
        yy_state_t *yyss1 = yyss;
        union yyalloc *yyptr =
          YY_CAST (union yyalloc *,
                   YYSTACK_ALLOC (YY_CAST (YYSIZE_T, YYSTACK_BYTES (yystacksize))));
        if (! yyptr)
          YYNOMEM;
        YYSTACK_RELOCATE (yyss_alloc, yyss);
        YYSTACK_RELOCATE (yyvs_alloc, yyvs);
        YYSTACK_RELOCATE (yyls_alloc, yyls);
#  undef YYSTACK_RELOCATE
        if (yyss1 != yyssa)
          YYSTACK_FREE (yyss1);
      }
# endif

      yyssp = yyss + yysize - 1;
      yyvsp = yyvs + yysize - 1;
      yylsp = yyls + yysize - 1;

      YY_IGNORE_USELESS_CAST_BEGIN
      YYDPRINTF ((stderr, "Stack size increased to %ld\n",
                  YY_CAST (long, yystacksize)));
      YY_IGNORE_USELESS_CAST_END

      if (yyss + yystacksize - 1 <= yyssp)
        YYABORT;
    }
#endif /* !defined yyoverflow && !defined YYSTACK_RELOCATE */


  if (yystate == YYFINAL)
    YYACCEPT;

  goto yybackup;


/*-----------.
| yybackup.  |
`-----------*/
yybackup:
  /* Do appropriate processing given the current state.  Read a
     lookahead token if we need one and don't already have one.  */

  /* First try to decide what to do without reference to lookahead token.  */
  yyn = yypact[yystate];
  if (yypact_value_is_default (yyn))
    goto yydefault;

  /* Not known => get a lookahead token if don't already have one.  */

  /* YYCHAR is either empty, or end-of-input, or a valid lookahead.  */
  if (yychar == YYEMPTY)
    {
      YYDPRINTF ((stderr, "Reading a token\n"));
      yychar = yylex (&yylval, &yylloc);
    }

  if (yychar <= YYEOF)
    {
      yychar = YYEOF;
      yytoken = YYSYMBOL_YYEOF;
      YYDPRINTF ((stderr, "Now at end of input.\n"));
    }
  else if (yychar == YYerror)
    {
      /* The scanner already issued an error message, process directly
         to error recovery.  But do not keep the error token as
         lookahead, it is too special and may lead us to an endless
         loop in error recovery. */
      yychar = YYUNDEF;
      yytoken = YYSYMBOL_YYerror;
      yyerror_range[1] = yylloc;
      goto yyerrlab1;
    }
  else
    {
      yytoken = YYTRANSLATE (yychar);
      YY_SYMBOL_PRINT ("Next token is", yytoken, &yylval, &yylloc);
    }

  /* If the proper action on seeing token YYTOKEN is to reduce or to
     detect an error, take that action.  */
  yyn += yytoken;
  if (yyn < 0 || YYLAST < yyn || yycheck[yyn] != yytoken)
    goto yydefault;
  yyn = yytable[yyn];
  if (yyn <= 0)
    {
      if (yytable_value_is_error (yyn))
        goto yyerrlab;
      yyn = -yyn;
      goto yyreduce;
    }

  /* Count tokens shifted since error; after three, turn off error
     status.  */
  if (yyerrstatus)
    yyerrstatus--;

  /* Shift the lookahead token.  */
  YY_SYMBOL_PRINT ("Shifting", yytoken, &yylval, &yylloc);
  yystate = yyn;
  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  *++yyvsp = yylval;
  YY_IGNORE_MAYBE_UNINITIALIZED_END
  *++yylsp = yylloc;

  /* Discard the shifted token.  */
  yychar = YYEMPTY;
  goto yynewstate;


/*-----------------------------------------------------------.
| yydefault -- do the default action for the current state.  |
`-----------------------------------------------------------*/
yydefault:
  yyn = yydefact[yystate];
  if (yyn == 0)
    goto yyerrlab;
  goto yyreduce;


/*-----------------------------.
| yyreduce -- do a reduction.  |
`-----------------------------*/
yyreduce:
  /* yyn is the number of a rule to reduce with.  */
  yylen = yyr2[yyn];

  /* If YYLEN is nonzero, implement the default value of the action:
     '$$ = $1'.

     Otherwise, the following line sets YYVAL to garbage.
     This behavior is undocumented and Bison
     users should not rely upon it.  Assigning to YYVAL
     unconditionally makes the parser a bit smaller, and it avoids a
     GCC warning that YYVAL may be used uninitialized.  */
  yyval = yyvsp[1-yylen];

  /* Default location. */
  YYLLOC_DEFAULT (yyloc, (yylsp - yylen), yylen);
  yyerror_range[1] = yyloc;
  YY_REDUCE_PRINT (yyn);
  switch (yyn)
    {
  case 2: /* start: stmt ';'  */
#line 68 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        parse_tree = (yyvsp[-1].sv_node);
        YYACCEPT;
    }
#line 1768 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 3: /* start: SET OUTPUT_FILE VALUE_BOOL  */
#line 73 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        ast::SetKnobType type = ast::SetKnobType::OutputFile;
        parse_tree = std::make_shared<SetStmt>(type, (yyvsp[0].sv_bool));
        YYACCEPT;
    }
#line 1778 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 4: /* start: HELP  */
#line 79 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        parse_tree = std::make_shared<Help>();
        YYACCEPT;
    }
#line 1787 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 5: /* start: EXIT  */
#line 84 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        parse_tree = nullptr;
        YYACCEPT;
    }
#line 1796 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 6: /* start: T_EOF  */
#line 89 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        parse_tree = nullptr;
        YYACCEPT;
    }
#line 1805 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 12: /* txnStmt: TXN_BEGIN  */
#line 105 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<TxnBegin>();
    }
#line 1813 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 13: /* txnStmt: TXN_COMMIT  */
#line 109 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<TxnCommit>();
    }
#line 1821 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 14: /* txnStmt: TXN_ABORT  */
#line 113 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<TxnAbort>();
    }
#line 1829 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 15: /* txnStmt: TXN_ROLLBACK  */
#line 117 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<TxnRollback>();
    }
#line 1837 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 16: /* dbStmt: SHOW TABLES  */
#line 124 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<ShowTables>();
    }
#line 1845 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 17: /* dbStmt: SHOW INDEX FROM tbName  */
#line 128 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<ShowIndex>((yyvsp[0].sv_str));
    }
#line 1853 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 18: /* setStmt: SET set_knob_type '=' VALUE_BOOL  */
#line 135 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<SetStmt>((yyvsp[-2].sv_setKnobType), (yyvsp[0].sv_bool));
    }
#line 1861 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 19: /* setStmt: SET OUTPUT_FILE VALUE_BOOL  */
#line 139 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        ast::SetKnobType type = ast::SetKnobType::OutputFile;
        (yyval.sv_node) = std::make_shared<SetStmt>(type, (yyvsp[0].sv_bool));
    }
#line 1870 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 20: /* setStmt: SET TRANSACTION ISOLATION LEVEL SNAPSHOT ISOLATION  */
#line 144 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<SetTransactionIsolation>(false);
    }
#line 1878 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 21: /* setStmt: SET TRANSACTION ISOLATION LEVEL SERIALIZABLE  */
#line 148 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<SetTransactionIsolation>(true);
    }
#line 1886 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 22: /* ddl: CREATE TABLE tbName '(' fieldList ')'  */
#line 155 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<CreateTable>((yyvsp[-3].sv_str), (yyvsp[-1].sv_fields));
    }
#line 1894 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 23: /* ddl: DROP TABLE tbName  */
#line 159 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<DropTable>((yyvsp[0].sv_str));
    }
#line 1902 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 24: /* ddl: DESC tbName  */
#line 163 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<DescTable>((yyvsp[0].sv_str));
    }
#line 1910 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 25: /* ddl: CREATE INDEX tbName '(' colNameList ')'  */
#line 167 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<CreateIndex>((yyvsp[-3].sv_str), (yyvsp[-1].sv_strs));
    }
#line 1918 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 26: /* ddl: CREATE STATIC_CHECKPOINT  */
#line 171 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<StaticCheckpoint>();
    }
#line 1926 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 27: /* ddl: DROP INDEX tbName '(' colNameList ')'  */
#line 175 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<DropIndex>((yyvsp[-3].sv_str), (yyvsp[-1].sv_strs));
    }
#line 1934 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 28: /* dml: INSERT INTO tbName VALUES '(' valueList ')'  */
#line 182 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<InsertStmt>((yyvsp[-4].sv_str), (yyvsp[-1].sv_vals));
    }
#line 1942 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 29: /* dml: LOAD PATH INTO tbName  */
#line 186 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<LoadStmt>((yyvsp[-2].sv_str), (yyvsp[0].sv_str));
    }
#line 1950 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 30: /* dml: DELETE FROM tbName optWhereClause  */
#line 190 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<DeleteStmt>((yyvsp[-1].sv_str), (yyvsp[0].sv_conds));
    }
#line 1958 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 31: /* dml: UPDATE tbName SET setClauses optWhereClause  */
#line 194 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<UpdateStmt>((yyvsp[-3].sv_str), (yyvsp[-1].sv_set_clauses), (yyvsp[0].sv_conds));
    }
#line 1966 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 34: /* selectStmt: SELECT select_list FROM '(' union_stmt ')' AS tbName optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause  */
#line 203 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        TableRef ref{.tab_name = "", .alias = (yyvsp[-5].sv_str), .derived_union = (yyvsp[-8].sv_union)};
        (yyval.sv_node) = std::make_shared<SelectStmt>((yyvsp[-11].sv_select_items), std::vector<TableRef>{ref}, (yyvsp[-4].sv_conds), (yyvsp[-3].sv_cols), (yyvsp[-2].sv_conds), (yyvsp[-1].sv_orderbys), (yyvsp[0].sv_int), (yyvsp[0].sv_int) >= 0);
    }
#line 1975 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 35: /* selectStmt: SELECT select_list FROM '(' union_stmt ')' tbName optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause  */
#line 208 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        TableRef ref{.tab_name = "", .alias = (yyvsp[-5].sv_str), .derived_union = (yyvsp[-7].sv_union)};
        (yyval.sv_node) = std::make_shared<SelectStmt>((yyvsp[-10].sv_select_items), std::vector<TableRef>{ref}, (yyvsp[-4].sv_conds), (yyvsp[-3].sv_cols), (yyvsp[-2].sv_conds), (yyvsp[-1].sv_orderbys), (yyvsp[0].sv_int), (yyvsp[0].sv_int) >= 0);
    }
#line 1984 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 36: /* selectStmt: EXPLAIN ANALYZE simpleSelectStmt  */
#line 213 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_node) = std::make_shared<ExplainAnalyze>(std::dynamic_pointer_cast<SelectStmt>((yyvsp[0].sv_node)));
    }
#line 1992 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 37: /* simpleSelectStmt: SELECT select_list FROM tableList optWhereClause opt_group_clause opt_having_clause opt_order_clause opt_limit_clause  */
#line 220 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        auto conds = (yyvsp[-5].sv_table_list).join_conds;
        conds.insert(conds.end(), (yyvsp[-4].sv_conds).begin(), (yyvsp[-4].sv_conds).end());
        (yyval.sv_node) = std::make_shared<SelectStmt>((yyvsp[-7].sv_select_items), (yyvsp[-5].sv_table_list).tabs, conds, (yyvsp[-3].sv_cols), (yyvsp[-2].sv_conds), (yyvsp[-1].sv_orderbys), (yyvsp[0].sv_int), (yyvsp[0].sv_int) >= 0);
    }
#line 2002 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 38: /* union_stmt: union_branches  */
#line 229 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_union) = std::make_shared<UnionStmt>((yyvsp[0].sv_select_stmts));
    }
#line 2010 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 39: /* union_branches: simpleSelectStmt UNION simpleSelectStmt  */
#line 236 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_stmts) = std::vector<std::shared_ptr<SelectStmt>>{
            std::dynamic_pointer_cast<SelectStmt>((yyvsp[-2].sv_node)),
            std::dynamic_pointer_cast<SelectStmt>((yyvsp[0].sv_node))
        };
    }
#line 2021 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 40: /* union_branches: union_branches UNION simpleSelectStmt  */
#line 243 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_stmts) = (yyvsp[-2].sv_select_stmts);
        (yyval.sv_select_stmts).push_back(std::dynamic_pointer_cast<SelectStmt>((yyvsp[0].sv_node)));
    }
#line 2030 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 41: /* fieldList: field  */
#line 251 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_fields) = std::vector<std::shared_ptr<Field>>{(yyvsp[0].sv_field)};
    }
#line 2038 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 42: /* fieldList: fieldList ',' field  */
#line 255 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_fields) = (yyvsp[-2].sv_fields);
        (yyval.sv_fields).push_back((yyvsp[0].sv_field));
    }
#line 2047 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 43: /* colNameList: colName  */
#line 263 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_strs) = std::vector<std::string>{(yyvsp[0].sv_str)};
    }
#line 2055 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 44: /* colNameList: colNameList ',' colName  */
#line 267 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_strs) = (yyvsp[-2].sv_strs);
        (yyval.sv_strs).push_back((yyvsp[0].sv_str));
    }
#line 2064 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 45: /* field: colName type  */
#line 275 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_field) = std::make_shared<ColDef>((yyvsp[-1].sv_str), (yyvsp[0].sv_type_len));
    }
#line 2072 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 46: /* type: INT  */
#line 282 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_type_len) = std::make_shared<TypeLen>(SV_TYPE_INT, sizeof(int));
    }
#line 2080 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 47: /* type: CHAR '(' VALUE_INT ')'  */
#line 286 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_type_len) = std::make_shared<TypeLen>(SV_TYPE_STRING, (yyvsp[-1].sv_int));
    }
#line 2088 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 48: /* type: FLOAT  */
#line 290 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_type_len) = std::make_shared<TypeLen>(SV_TYPE_FLOAT, sizeof(float));
    }
#line 2096 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 49: /* valueList: value  */
#line 297 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_vals) = std::vector<std::shared_ptr<Value>>{(yyvsp[0].sv_val)};
    }
#line 2104 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 50: /* valueList: valueList ',' value  */
#line 301 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_vals) = (yyvsp[-2].sv_vals);
        (yyval.sv_vals).push_back((yyvsp[0].sv_val));
    }
#line 2113 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 51: /* value: VALUE_INT  */
#line 309 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_val) = std::make_shared<IntLit>((yyvsp[0].sv_int));
    }
#line 2121 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 52: /* value: VALUE_FLOAT  */
#line 313 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_val) = std::make_shared<FloatLit>((yyvsp[0].sv_float), (yyvsp[0].sv_str));
    }
#line 2129 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 53: /* value: VALUE_STRING  */
#line 317 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_val) = std::make_shared<StringLit>((yyvsp[0].sv_str));
    }
#line 2137 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 54: /* value: VALUE_BOOL  */
#line 321 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_val) = std::make_shared<BoolLit>((yyvsp[0].sv_bool));
    }
#line 2145 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 55: /* condition: expr op expr  */
#line 328 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_cond) = std::make_shared<BinaryExpr>((yyvsp[-2].sv_expr), (yyvsp[-1].sv_comp_op), (yyvsp[0].sv_expr));
    }
#line 2153 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 56: /* optWhereClause: %empty  */
#line 334 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                      { (yyval.sv_conds) = {}; }
#line 2159 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 57: /* optWhereClause: WHERE whereClause  */
#line 336 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = (yyvsp[0].sv_conds);
    }
#line 2167 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 58: /* whereClause: condition  */
#line 343 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = std::vector<std::shared_ptr<BinaryExpr>>{(yyvsp[0].sv_cond)};
    }
#line 2175 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 59: /* whereClause: whereClause AND condition  */
#line 347 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = (yyvsp[-2].sv_conds);
        (yyval.sv_conds).push_back((yyvsp[0].sv_cond));
    }
#line 2184 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 60: /* col: tbName '.' colName  */
#line 355 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_col) = std::make_shared<Col>((yyvsp[-2].sv_str), (yyvsp[0].sv_str));
    }
#line 2192 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 61: /* col: colName  */
#line 359 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_col) = std::make_shared<Col>("", (yyvsp[0].sv_str));
    }
#line 2200 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 62: /* op: '='  */
#line 366 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_EQ;
    }
#line 2208 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 63: /* op: '<'  */
#line 370 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_LT;
    }
#line 2216 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 64: /* op: '>'  */
#line 374 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_GT;
    }
#line 2224 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 65: /* op: NEQ  */
#line 378 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_NE;
    }
#line 2232 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 66: /* op: LEQ  */
#line 382 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_LE;
    }
#line 2240 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 67: /* op: GEQ  */
#line 386 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_comp_op) = SV_OP_GE;
    }
#line 2248 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 68: /* expr: value  */
#line 393 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::static_pointer_cast<Expr>((yyvsp[0].sv_val));
    }
#line 2256 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 69: /* expr: col  */
#line 397 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::static_pointer_cast<Expr>((yyvsp[0].sv_col));
    }
#line 2264 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 71: /* aggExpr: COUNT '(' col ')'  */
#line 405 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_COUNT, (yyvsp[-1].sv_col), false);
    }
#line 2272 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 72: /* aggExpr: COUNT '(' DISTINCT col ')'  */
#line 409 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_COUNT, (yyvsp[-1].sv_col), false, true);
    }
#line 2280 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 73: /* aggExpr: COUNT '(' DISTINCT '(' col ')' ')'  */
#line 413 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_COUNT, (yyvsp[-2].sv_col), false, true);
    }
#line 2288 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 74: /* aggExpr: MAX '(' col ')'  */
#line 417 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_MAX, (yyvsp[-1].sv_col), false);
    }
#line 2296 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 75: /* aggExpr: MIN '(' col ')'  */
#line 421 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_MIN, (yyvsp[-1].sv_col), false);
    }
#line 2304 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 76: /* aggExpr: SUM '(' col ')'  */
#line 425 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_SUM, (yyvsp[-1].sv_col), false);
    }
#line 2312 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 77: /* aggExpr: AVG '(' col ')'  */
#line 429 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_AVG, (yyvsp[-1].sv_col), false);
    }
#line 2320 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 78: /* aggExpr: COUNT '(' '*' ')'  */
#line 433 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::make_shared<AggExpr>(AGG_COUNT, nullptr, true);
    }
#line 2328 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 79: /* setClauses: setClause  */
#line 440 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clauses) = std::vector<std::shared_ptr<SetClause>>{(yyvsp[0].sv_set_clause)};
    }
#line 2336 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 80: /* setClauses: setClauses ',' setClause  */
#line 444 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clauses) = (yyvsp[-2].sv_set_clauses);
        (yyval.sv_set_clauses).push_back((yyvsp[0].sv_set_clause));
    }
#line 2345 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 81: /* setClause: colName '=' value  */
#line 452 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-2].sv_str), (yyvsp[0].sv_val));
    }
#line 2353 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 82: /* setClause: colName '=' col  */
#line 456 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-2].sv_str), (yyvsp[0].sv_col));
    }
#line 2361 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 83: /* setClause: colName '=' col '+' value  */
#line 460 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-4].sv_str), (yyvsp[-2].sv_col), '+', (yyvsp[0].sv_val));
    }
#line 2369 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 84: /* setClause: colName '=' col VALUE_INT  */
#line 464 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        auto delta = std::make_shared<IntLit>((yyvsp[0].sv_int));
        char op = delta->val < 0 ? '-' : '+';
        if (delta->val < 0) {
            delta->val = -delta->val;
        }
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-3].sv_str), (yyvsp[-1].sv_col), op, delta);
    }
#line 2382 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 85: /* setClause: colName '=' col VALUE_FLOAT  */
#line 473 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        auto delta = std::make_shared<FloatLit>((yyvsp[0].sv_float), (yyvsp[0].sv_str));
        char op = delta->val < 0 ? '-' : '+';
        if (delta->val < 0) {
            delta->val = -delta->val;
        }
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-3].sv_str), (yyvsp[-1].sv_col), op, delta);
    }
#line 2395 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 86: /* setClause: colName '=' col '-' value  */
#line 482 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_set_clause) = std::make_shared<SetClause>((yyvsp[-4].sv_str), (yyvsp[-2].sv_col), '-', (yyvsp[0].sv_val));
    }
#line 2403 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 87: /* select_list: select_item  */
#line 489 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_items) = std::vector<std::shared_ptr<SelectItem>>{(yyvsp[0].sv_select_item)};
    }
#line 2411 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 88: /* select_list: select_list ',' select_item  */
#line 493 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_items) = (yyvsp[-2].sv_select_items);
        (yyval.sv_select_items).push_back((yyvsp[0].sv_select_item));
    }
#line 2420 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 89: /* select_item: select_expr  */
#line 501 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_item) = std::make_shared<SelectItem>((yyvsp[0].sv_expr), "");
    }
#line 2428 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 90: /* select_item: select_expr AS colName  */
#line 505 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_item) = std::make_shared<SelectItem>((yyvsp[-2].sv_expr), (yyvsp[0].sv_str));
    }
#line 2436 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 91: /* select_item: select_expr colName  */
#line 509 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_select_item) = std::make_shared<SelectItem>((yyvsp[-1].sv_expr), (yyvsp[0].sv_str));
    }
#line 2444 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 92: /* select_expr: '*'  */
#line 516 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = nullptr;
    }
#line 2452 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 93: /* select_expr: col  */
#line 520 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_expr) = std::static_pointer_cast<Expr>((yyvsp[0].sv_col));
    }
#line 2460 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 95: /* tableList: tableRef  */
#line 528 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_list).tabs = std::vector<TableRef>{(yyvsp[0].sv_table_ref)};
    }
#line 2468 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 96: /* tableList: tableList ',' tableRef  */
#line 532 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_list) = (yyvsp[-2].sv_table_list);
        (yyval.sv_table_list).tabs.push_back((yyvsp[0].sv_table_ref));
    }
#line 2477 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 97: /* tableList: tableList JOIN tableRef ON whereClause  */
#line 537 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_list) = (yyvsp[-4].sv_table_list);
        (yyval.sv_table_list).tabs.push_back((yyvsp[-2].sv_table_ref));
        (yyval.sv_table_list).join_conds.insert((yyval.sv_table_list).join_conds.end(), (yyvsp[0].sv_conds).begin(), (yyvsp[0].sv_conds).end());
    }
#line 2487 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 98: /* tableList: tableList JOIN tableRef  */
#line 543 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_list) = (yyvsp[-2].sv_table_list);
        (yyval.sv_table_list).tabs.push_back((yyvsp[0].sv_table_ref));
    }
#line 2496 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 99: /* tableRef: tbName  */
#line 551 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_ref) = {.tab_name = (yyvsp[0].sv_str), .alias = ""};
    }
#line 2504 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 100: /* tableRef: tbName IDENTIFIER  */
#line 555 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_ref) = {.tab_name = (yyvsp[-1].sv_str), .alias = (yyvsp[0].sv_str)};
    }
#line 2512 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 101: /* tableRef: tbName AS IDENTIFIER  */
#line 559 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_table_ref) = {.tab_name = (yyvsp[-2].sv_str), .alias = (yyvsp[0].sv_str)};
    }
#line 2520 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 102: /* opt_order_clause: ORDER BY order_clauses  */
#line 566 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_orderbys) = (yyvsp[0].sv_orderbys);
    }
#line 2528 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 103: /* opt_order_clause: %empty  */
#line 569 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                      { (yyval.sv_orderbys) = {}; }
#line 2534 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 104: /* order_clauses: order_clause  */
#line 574 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_orderbys) = std::vector<std::shared_ptr<OrderBy>>{(yyvsp[0].sv_orderby)};
    }
#line 2542 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 105: /* order_clauses: order_clauses ',' order_clause  */
#line 578 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_orderbys) = (yyvsp[-2].sv_orderbys);
        (yyval.sv_orderbys).push_back((yyvsp[0].sv_orderby));
    }
#line 2551 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 106: /* order_clause: col opt_asc_desc  */
#line 586 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    { 
        (yyval.sv_orderby) = std::make_shared<OrderBy>((yyvsp[-1].sv_col), (yyvsp[0].sv_orderby_dir));
    }
#line 2559 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 107: /* opt_asc_desc: ASC  */
#line 592 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                 { (yyval.sv_orderby_dir) = OrderBy_ASC;     }
#line 2565 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 108: /* opt_asc_desc: DESC  */
#line 593 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                 { (yyval.sv_orderby_dir) = OrderBy_DESC;    }
#line 2571 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 109: /* opt_asc_desc: %empty  */
#line 594 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
            { (yyval.sv_orderby_dir) = OrderBy_DEFAULT; }
#line 2577 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 110: /* opt_group_clause: GROUP BY group_clause  */
#line 599 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_cols) = (yyvsp[0].sv_cols);
    }
#line 2585 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 111: /* opt_group_clause: %empty  */
#line 602 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                      { (yyval.sv_cols) = {}; }
#line 2591 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 112: /* group_clause: col  */
#line 607 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_cols) = std::vector<std::shared_ptr<Col>>{(yyvsp[0].sv_col)};
    }
#line 2599 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 113: /* group_clause: group_clause ',' col  */
#line 611 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_cols) = (yyvsp[-2].sv_cols);
        (yyval.sv_cols).push_back((yyvsp[0].sv_col));
    }
#line 2608 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 114: /* opt_having_clause: HAVING having_clause  */
#line 619 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = (yyvsp[0].sv_conds);
    }
#line 2616 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 115: /* opt_having_clause: %empty  */
#line 622 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                      { (yyval.sv_conds) = {}; }
#line 2622 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 116: /* having_clause: condition  */
#line 627 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = std::vector<std::shared_ptr<BinaryExpr>>{(yyvsp[0].sv_cond)};
    }
#line 2630 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 117: /* having_clause: having_clause AND condition  */
#line 631 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_conds) = (yyvsp[-2].sv_conds);
        (yyval.sv_conds).push_back((yyvsp[0].sv_cond));
    }
#line 2639 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 118: /* opt_limit_clause: LIMIT VALUE_INT  */
#line 639 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
    {
        (yyval.sv_int) = (yyvsp[0].sv_int);
    }
#line 2647 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 119: /* opt_limit_clause: %empty  */
#line 642 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                      { (yyval.sv_int) = -1; }
#line 2653 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 120: /* set_knob_type: ENABLE_NESTLOOP  */
#line 646 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                    { (yyval.sv_setKnobType) = EnableNestLoop; }
#line 2659 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;

  case 121: /* set_knob_type: ENABLE_SORTMERGE  */
#line 647 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"
                         { (yyval.sv_setKnobType) = EnableSortMerge; }
#line 2665 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"
    break;


#line 2669 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.tab.cpp"

      default: break;
    }
  /* User semantic actions sometimes alter yychar, and that requires
     that yytoken be updated with the new translation.  We take the
     approach of translating immediately before every use of yytoken.
     One alternative is translating here after every semantic action,
     but that translation would be missed if the semantic action invokes
     YYABORT, YYACCEPT, or YYERROR immediately after altering yychar or
     if it invokes YYBACKUP.  In the case of YYABORT or YYACCEPT, an
     incorrect destructor might then be invoked immediately.  In the
     case of YYERROR or YYBACKUP, subsequent parser actions might lead
     to an incorrect destructor call or verbose syntax error message
     before the lookahead is translated.  */
  YY_SYMBOL_PRINT ("-> $$ =", YY_CAST (yysymbol_kind_t, yyr1[yyn]), &yyval, &yyloc);

  YYPOPSTACK (yylen);
  yylen = 0;

  *++yyvsp = yyval;
  *++yylsp = yyloc;

  /* Now 'shift' the result of the reduction.  Determine what state
     that goes to, based on the state we popped back to and the rule
     number reduced by.  */
  {
    const int yylhs = yyr1[yyn] - YYNTOKENS;
    const int yyi = yypgoto[yylhs] + *yyssp;
    yystate = (0 <= yyi && yyi <= YYLAST && yycheck[yyi] == *yyssp
               ? yytable[yyi]
               : yydefgoto[yylhs]);
  }

  goto yynewstate;


/*--------------------------------------.
| yyerrlab -- here on detecting error.  |
`--------------------------------------*/
yyerrlab:
  /* Make sure we have latest lookahead translation.  See comments at
     user semantic actions for why this is necessary.  */
  yytoken = yychar == YYEMPTY ? YYSYMBOL_YYEMPTY : YYTRANSLATE (yychar);
  /* If not already recovering from an error, report this error.  */
  if (!yyerrstatus)
    {
      ++yynerrs;
      {
        yypcontext_t yyctx
          = {yyssp, yytoken, &yylloc};
        char const *yymsgp = YY_("syntax error");
        int yysyntax_error_status;
        yysyntax_error_status = yysyntax_error (&yymsg_alloc, &yymsg, &yyctx);
        if (yysyntax_error_status == 0)
          yymsgp = yymsg;
        else if (yysyntax_error_status == -1)
          {
            if (yymsg != yymsgbuf)
              YYSTACK_FREE (yymsg);
            yymsg = YY_CAST (char *,
                             YYSTACK_ALLOC (YY_CAST (YYSIZE_T, yymsg_alloc)));
            if (yymsg)
              {
                yysyntax_error_status
                  = yysyntax_error (&yymsg_alloc, &yymsg, &yyctx);
                yymsgp = yymsg;
              }
            else
              {
                yymsg = yymsgbuf;
                yymsg_alloc = sizeof yymsgbuf;
                yysyntax_error_status = YYENOMEM;
              }
          }
        yyerror (&yylloc, yymsgp);
        if (yysyntax_error_status == YYENOMEM)
          YYNOMEM;
      }
    }

  yyerror_range[1] = yylloc;
  if (yyerrstatus == 3)
    {
      /* If just tried and failed to reuse lookahead token after an
         error, discard it.  */

      if (yychar <= YYEOF)
        {
          /* Return failure if at end of input.  */
          if (yychar == YYEOF)
            YYABORT;
        }
      else
        {
          yydestruct ("Error: discarding",
                      yytoken, &yylval, &yylloc);
          yychar = YYEMPTY;
        }
    }

  /* Else will try to reuse lookahead token after shifting the error
     token.  */
  goto yyerrlab1;


/*---------------------------------------------------.
| yyerrorlab -- error raised explicitly by YYERROR.  |
`---------------------------------------------------*/
yyerrorlab:
  /* Pacify compilers when the user code never invokes YYERROR and the
     label yyerrorlab therefore never appears in user code.  */
  if (0)
    YYERROR;
  ++yynerrs;

  /* Do not reclaim the symbols of the rule whose action triggered
     this YYERROR.  */
  YYPOPSTACK (yylen);
  yylen = 0;
  YY_STACK_PRINT (yyss, yyssp);
  yystate = *yyssp;
  goto yyerrlab1;


/*-------------------------------------------------------------.
| yyerrlab1 -- common code for both syntax error and YYERROR.  |
`-------------------------------------------------------------*/
yyerrlab1:
  yyerrstatus = 3;      /* Each real token shifted decrements this.  */

  /* Pop stack until we find a state that shifts the error token.  */
  for (;;)
    {
      yyn = yypact[yystate];
      if (!yypact_value_is_default (yyn))
        {
          yyn += YYSYMBOL_YYerror;
          if (0 <= yyn && yyn <= YYLAST && yycheck[yyn] == YYSYMBOL_YYerror)
            {
              yyn = yytable[yyn];
              if (0 < yyn)
                break;
            }
        }

      /* Pop the current state because it cannot handle the error token.  */
      if (yyssp == yyss)
        YYABORT;

      yyerror_range[1] = *yylsp;
      yydestruct ("Error: popping",
                  YY_ACCESSING_SYMBOL (yystate), yyvsp, yylsp);
      YYPOPSTACK (1);
      yystate = *yyssp;
      YY_STACK_PRINT (yyss, yyssp);
    }

  YY_IGNORE_MAYBE_UNINITIALIZED_BEGIN
  *++yyvsp = yylval;
  YY_IGNORE_MAYBE_UNINITIALIZED_END

  yyerror_range[2] = yylloc;
  ++yylsp;
  YYLLOC_DEFAULT (*yylsp, yyerror_range, 2);

  /* Shift the error token.  */
  YY_SYMBOL_PRINT ("Shifting", YY_ACCESSING_SYMBOL (yyn), yyvsp, yylsp);

  yystate = yyn;
  goto yynewstate;


/*-------------------------------------.
| yyacceptlab -- YYACCEPT comes here.  |
`-------------------------------------*/
yyacceptlab:
  yyresult = 0;
  goto yyreturnlab;


/*-----------------------------------.
| yyabortlab -- YYABORT comes here.  |
`-----------------------------------*/
yyabortlab:
  yyresult = 1;
  goto yyreturnlab;


/*-----------------------------------------------------------.
| yyexhaustedlab -- YYNOMEM (memory exhaustion) comes here.  |
`-----------------------------------------------------------*/
yyexhaustedlab:
  yyerror (&yylloc, YY_("memory exhausted"));
  yyresult = 2;
  goto yyreturnlab;


/*----------------------------------------------------------.
| yyreturnlab -- parsing is finished, clean up and return.  |
`----------------------------------------------------------*/
yyreturnlab:
  if (yychar != YYEMPTY)
    {
      /* Make sure we have latest lookahead translation.  See comments at
         user semantic actions for why this is necessary.  */
      yytoken = YYTRANSLATE (yychar);
      yydestruct ("Cleanup: discarding lookahead",
                  yytoken, &yylval, &yylloc);
    }
  /* Do not reclaim the symbols of the rule whose action triggered
     this YYABORT or YYACCEPT.  */
  YYPOPSTACK (yylen);
  YY_STACK_PRINT (yyss, yyssp);
  while (yyssp != yyss)
    {
      yydestruct ("Cleanup: popping",
                  YY_ACCESSING_SYMBOL (+*yyssp), yyvsp, yylsp);
      YYPOPSTACK (1);
    }
#ifndef yyoverflow
  if (yyss != yyssa)
    YYSTACK_FREE (yyss);
#endif
  if (yymsg != yymsgbuf)
    YYSTACK_FREE (yymsg);
  return yyresult;
}

#line 653 "/mnt/d/大二下/数据库比赛/性能-db2026-x1/src/parser/yacc.y"

