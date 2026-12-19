#pragma once

#include <clang/AST/ASTConsumer.h>
#include <clang/AST/RecursiveASTVisitor.h>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/Frontend/FrontendAction.h>
#include <clang/Tooling/Tooling.h>

class ASTVisitor : public clang::RecursiveASTVisitor<ASTVisitor>
{
public:
    explicit ASTVisitor(clang::ASTContext *context) : context_(context) {}

    bool VisitBinaryOperator(clang::BinaryOperator *op);
    bool VisitImplicitCastExpr(clang::ImplicitCastExpr *cast);
    bool VisitIfStmt(clang::IfStmt *stmt);
    bool VisitForStmt(clang::ForStmt *stmt);
    bool VisitWhileStmt(clang::WhileStmt *stmt);
    bool VisitSwitchStmt(clang::SwitchStmt *stmt);
    bool VisitArraySubscriptExpr(clang::ArraySubscriptExpr *e);
    bool VisitCompoundStmt(clang::CompoundStmt *block);
    bool VisitCallExpr(clang::CallExpr *call);
    bool VisitCXXDeleteExpr(clang::CXXDeleteExpr *del);
    bool VisitVarDecl(clang::VarDecl *var);
    bool VisitFunctionDecl(clang::FunctionDecl *fn);
    bool TraverseFunctionDecl(clang::FunctionDecl *fn);
    bool TraverseCXXDestructorDecl(clang::CXXDestructorDecl *dtor);
    bool VisitCXXTryStmt(clang::CXXTryStmt *stmt);
    bool VisitCXXCatchStmt(clang::CXXCatchStmt *stmt);
    bool VisitCXXThrowExpr(clang::CXXThrowExpr *expr);
    bool VisitCXXForRangeStmt(clang::CXXForRangeStmt *stmt);
    bool VisitCStyleCastExpr(clang::CStyleCastExpr *cast);

private:
    clang::FunctionDecl *currentFunction_ = nullptr;
    clang::ASTContext *context_;
};

class AnalyzerASTConsumer : public clang::ASTConsumer
{
public:
    explicit AnalyzerASTConsumer(clang::ASTContext *context) : visitor_(context) {}

    void HandleTranslationUnit(clang::ASTContext &context) override
    {
        visitor_.TraverseDecl(context.getTranslationUnitDecl());
    }

private:
    ASTVisitor visitor_;
};

class AnalyzerFrontendAction : public clang::ASTFrontendAction
{
public:
    std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(
        clang::CompilerInstance &compiler, llvm::StringRef file) override
    {
        return std::make_unique<AnalyzerASTConsumer>(&compiler.getASTContext());
    }
};