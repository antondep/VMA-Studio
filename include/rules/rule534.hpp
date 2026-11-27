#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Stmt.h>
#include <clang/AST/Expr.h>

class rule534
{
public:
    static void check(clang::ForStmt *stmt, clang::ASTContext *context);

private:
    static int getStepDirection(const clang::Expr *expr, const clang::VarDecl *&outVar);
    static int getCondDirection(const clang::Expr *expr, const clang::VarDecl *targetVar);
};