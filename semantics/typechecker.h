#ifndef TYPECHECKER_H

#define TYPECHECKER_H
#include "ast.h"

typedef struct {
    Program *source;
} TypeChecker;

TypeChecker init_checker(Program *source);
int checkTypes(TypeChecker *checker);

#endif