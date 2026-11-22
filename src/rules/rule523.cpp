#include "rules/rule523.hpp"
#include "diagnostics.hpp"
#include <clang/Basic/SourceManager.h>
#include <llvm/ADT/FoldingSet.h>

bool rule523::areEquivalentStmts(const clang::Stmt *lhs,
                                 const clang::Stmt *rhs,
                                 clang::ASTContext *context)
{
    if (!lhs || !rhs || !context)
        return false;

    if (const auto *compoundL = llvm::dyn_cast<clang::CompoundStmt>(lhs))
        if (compoundL->size() == 1)
            lhs = compoundL->body_front();

    if (const auto *compoundR = llvm::dyn_cast<clang::CompoundStmt>(rhs))
        if (compoundR->size() == 1)
            rhs = compoundR->body_front();

    llvm::FoldingSetNodeID idLHS, idRHS;
    lhs->Profile(idLHS, *context, true);
    rhs->Profile(idRHS, *context, true);

    return idLHS == idRHS;
}

void rule523::check(clang::IfStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::Stmt *thenBranch = stmt->getThen();
    const clang::Stmt *elseBranch = stmt->getElse();

    if (!thenBranch || !elseBranch || llvm::isa<clang::IfStmt>(elseBranch))
        return;

    if (areEquivalentStmts(thenBranch, elseBranch, context))
    {
        clang::SourceRange header(stmt->getIfLoc(), stmt->getRParenLoc());
        unsigned elseLine = context->getSourceManager().getSpellingLineNumber(stmt->getElseLoc());
        DiagnosticReporter::instance().report(
            523, stmt->getIfLoc(), header,
            "the 'then' statement is equivalent to the 'else' statement (else at line " +
                std::to_string(elseLine) + ")",
            *context);
    }
}