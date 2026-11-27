#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Stmt.h>
#include <clang/AST/Expr.h>

class rule654
{
public:
    static void check(clang::ForStmt *stmt, clang::ASTContext *context);

private:
    static bool extractInitValue(const clang::Stmt *initStmt,
                                 const clang::VarDecl *&outVar,
                                 llvm::APSInt &outVal);
    static bool evaluateCondition(const clang::Expr *condExpr,
                                  const clang::VarDecl *targetVar,
                                  const llvm::APSInt &initVal,
                                  bool &outResult);
};