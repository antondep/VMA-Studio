#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Expr.h>
#include <clang/AST/Stmt.h>
#include <llvm/ADT/APSInt.h>

#include <optional>
#include <string>

namespace utils
{
    void report(int rule, clang::SourceLocation caret, clang::SourceRange range,
                const std::string &message, clang::ASTContext &ctx);

    bool sameExpr(const clang::Expr *a, const clang::Expr *b, clang::ASTContext &ctx);

    bool sameStmt(const clang::Stmt *a, const clang::Stmt *b, clang::ASTContext &ctx);

    const clang::VarDecl *asVar(const clang::Expr *e);

    std::optional<llvm::APSInt> intValue(const clang::Expr *e);

    bool isZero(const clang::Expr *e);

    unsigned lineOf(clang::SourceLocation loc, clang::ASTContext &ctx);

    const clang::Expr *sizeofArg(const clang::Expr *e);

    bool refersTo(const clang::Stmt *s, const clang::VarDecl *var);

    const clang::Expr *asExprStmt(const clang::Stmt *s);
}