#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Stmt.h>
#include <clang/AST/Expr.h>

class rule533
{
public:
    static void check(clang::ForStmt *stmt, clang::ASTContext *context);

private:
    static const clang::VarDecl *extractModifiedVar(const clang::Expr *expr);
    static const clang::VarDecl *extractComparedVar(const clang::Expr *expr);
};