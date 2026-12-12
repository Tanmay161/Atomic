#include "ast.h"
#include "typechecker.h"
#include "error.h"

#define IS_NUMERIC(value) (value == DTYPE_FLOAT || value == DTYPE_INT)
#define IS_NUMERIC_OPERATION(left, right) (IS_NUMERIC(left) && IS_NUMERIC(right))

DataType tok_type_to_val[] = {
    [DATATYPE_INT] = DTYPE_INT,
    [DATATYPE_FLOAT] = DTYPE_FLOAT,
    [DATATYPE_STRING] = DTYPE_STR,
    [DATATYPE_BOOL] = DTYPE_BOOL,
};

DataType checkBinary(TypeChecker *checker, Expression *expr)
{
    DataType left = checkExpr(checker, expr->Binary.Left);
    DataType right = checkExpr(checker, expr->Binary.Right);

    switch (expr->Binary.Operator.type)
    {
    case PLUS:
    {
        if (IS_NUMERIC_OPERATION(left, right))
        {
            if (left == DTYPE_FLOAT || right == DTYPE_FLOAT)
            {
                return DTYPE_FLOAT;
            }
            else
                return DTYPE_INT;
        }
        else if (left == DTYPE_STR && right == DTYPE_STR)
        {
            return DTYPE_STR;
        }
        else
        {
            error_report(102, "Invalid operand types for binary operator '+'");        
        }
        break;
    }
    case MINUS:
    {
        if (IS_NUMERIC_OPERATION(left, right))
        {
            if (left == DTYPE_FLOAT || right == DTYPE_FLOAT)
            {
                return DTYPE_FLOAT;
            }
            else
                return DTYPE_INT;
        }
        else
        {
            error_report(102, "Invalid operand types for binary operator '-'");
        }
        break;
    }
    case STAR:
    {
        if (IS_NUMERIC_OPERATION(left, right))
        {
            if (left == DTYPE_FLOAT || right == DTYPE_FLOAT)
            {
                return DTYPE_FLOAT;
            }
            else
                return DTYPE_INT;
        }
        else
        {
            error_report(102, "Invalid operand types for binary operator '*'");
        }
        break;
    }
    case SLASH:
    {
        if (IS_NUMERIC_OPERATION(left, right))
        {
            return DTYPE_FLOAT;
        }
        else
        {
            error_report(102, "Invalid operand types for binary operator '/'");
        }
        break;
    }
    }
}

DataType checkUnary(TypeChecker *checker, Expression *expr) {
    DataType type = checkExpr(checker, expr->Unary.Expr);

    if (expr->Unary.Operator.type == NOT) {
        return DTYPE_BOOL;
    }
    else if (expr->Unary.Operator.type == MINUS) {
        if (IS_NUMERIC(type)) {
            return type;
        }
        else {
            error_report(102, "TypeError: Invalid operand type for unary operator '-'");
        }
    }
}

DataType checkExpr(TypeChecker *checker, Expression *expr)
{
    switch (expr->type)
    {
    case LITERAL:
    {
        switch (expr->Literal.type)
        {
        case TYPE_INTEGER:
        {
            expr->datatype = DTYPE_INT;
            return DTYPE_INT;
        }
        case TYPE_STRING:
        {
            expr->datatype = DTYPE_STR;
            return DTYPE_STR;
        }
        case TYPE_FALSE:
        {
            expr->datatype = DTYPE_BOOL;
            return DTYPE_BOOL;
        }
        case TYPE_TRUE:
        {
            expr->datatype = DTYPE_BOOL;
            return DTYPE_BOOL;
        }
        case TYPE_FLOAT:
        {
            expr->datatype = DTYPE_FLOAT;
            return DTYPE_FLOAT;
        }
        case TYPE_NIL:
        {
            expr->datatype = DTYPE_NIL;
            return DTYPE_NIL;
        }
        }
    }
    case BINARY:
    {
        expr->datatype = checkBinary(checker, expr);
        return expr->datatype;
    }
    case UNARY: {
        expr->datatype = checkUnary(checker, expr);
        return expr->datatype;
    }
    case GROUPING: {
        expr->datatype = checkExpr(checker, expr->Grouping.Expr);
        return expr->datatype;
    }
    case VARIABLE: {
        return expr->datatype;
    }
    case ASSIGNMENT: {
        DataType intended = checkExpr(checker, expr->Assignment.value);
    }
    }

    return 1;
}

int checkVarDecl(TypeChecker *checker, Statement *varDecl)
{
    VarDecl *stmt = varDecl->varDecl;
    if (stmt->initializer == NULL)
    {
        varDecl->datatype = DTYPE_NIL;
        return 1;
    }

    DataType required = tok_type_to_val[stmt->type];
    DataType init = checkExpr(checker, stmt->initializer);

    if (init == VAL_NIL)
    {
        return 1;
    }
    else if (init == required)
    {
        return 1;
    }
    error_report(101, "TypeError: Variable '%.*s' initialized with incorrect type.", stmt->len, stmt->name);
}

int checkStatement(TypeChecker *checker, Statement *stmt)
{
    switch (stmt->type)
    {
    case TYPE_VARDECL:
        checkVarDecl(checker, stmt); return 1;
    case TYPE_EXPR:
        checkExpr(checker, stmt->exprStmt->expr); return 1;
    }

    return 0;
}

int checkTypes(TypeChecker *checker)
{
    for (int i = 0; i < checker->source->count; i++)
    {
        if (checkStatement(checker, checker->source->statements[i]) == 0)
        {
            return 0;
        }
    }

    return 1;
}

TypeChecker init_checker(Program *source)
{
    TypeChecker checker = {0};
    checker.source = source;

    return checker;
}
