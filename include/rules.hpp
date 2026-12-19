#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/AST/Decl.h>
#include <clang/AST/Expr.h>
#include <clang/AST/ExprCXX.h>
#include <clang/AST/Stmt.h>

namespace rules
{
    // expressions.cpp
    void onBinaryOperator(const clang::BinaryOperator *op, clang::ASTContext &ctx);
    void onImplicitCast(const clang::ImplicitCastExpr *cast, clang::ASTContext &ctx);
    void onArraySubscript(const clang::ArraySubscriptExpr *e, clang::ASTContext &ctx);

    // conditions.cpp
    void onIf(const clang::IfStmt *stmt, clang::ASTContext &ctx);

    // loops.cpp
    void onFor(const clang::ForStmt *stmt, clang::ASTContext &ctx);
    void onWhile(const clang::WhileStmt *stmt, clang::ASTContext &ctx);

    // switch.cpp
    void onSwitch(const clang::SwitchStmt *stmt, clang::ASTContext &ctx);

    // statements.cpp
    void onBlock(const clang::CompoundStmt *block, clang::ASTContext &ctx);

    // memory.cpp
    void onCall(const clang::CallExpr *call, clang::ASTContext &ctx);
    void onDelete(const clang::CXXDeleteExpr *del, clang::ASTContext &ctx);

    // declarations.cpp
    void onVarDecl(const clang::VarDecl *var, clang::ASTContext &ctx);
    void onFunction(const clang::FunctionDecl *fn, clang::ASTContext &ctx);

    void assignmentInCondition(const clang::Expr *cond, clang::ASTContext &ctx);
    void oddSemicolon(const clang::Stmt *body, clang::SourceLocation keyword,
                      const char *keywordName, bool hasElse, clang::ASTContext &ctx);
    
    void onTry(const clang::CXXTryStmt *stmt, clang::ASTContext &ctx);
    void onCatch(const clang::CXXCatchStmt *stmt, clang::ASTContext &ctx);
    void onThrow(const clang::CXXThrowExpr *expr, const clang::FunctionDecl *enclosingFn, clang::ASTContext &ctx);

    void onContainerBinaryOp(const clang::BinaryOperator *op, clang::ASTContext &ctx);
    void onContainerCall(const clang::CallExpr *call, clang::ASTContext &ctx);
    void onRangeFor(const clang::CXXForRangeStmt *stmt, clang::ASTContext &ctx);
    void onLoopEndl(const clang::Stmt *body, clang::ASTContext &ctx);

    void onTypeBinaryOp(const clang::BinaryOperator *op, clang::ASTContext &ctx);
    void onTypeImplicitCast(const clang::ImplicitCastExpr *cast, clang::ASTContext &ctx);
    void onCStyleCast(const clang::CStyleCastExpr *cast, clang::ASTContext &ctx);
}