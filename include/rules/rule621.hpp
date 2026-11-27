#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Stmt.h>
#include <clang/AST/Expr.h>

class rule621
{
public:
    static void check(clang::ForStmt *stmt, clang::ASTContext *context);

private:
    static bool isZeroLiteral(const clang::Expr *expr);
    static bool isUnsignedVar(const clang::Expr *expr);
};