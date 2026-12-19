#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    const BinaryOperator *plainAssignment(const Stmt *s)
    {
        const auto *bin = dyn_cast_or_null<BinaryOperator>(asExprStmt(s));
        return bin && bin->getOpcode() == BO_Assign ? bin : nullptr;
    }

    // V519: x = 1; x = 2;  -- the first value is never used
    void assignedTwice(const Stmt *first, const Stmt *second, ASTContext &ctx)
    {
        const BinaryOperator *a = plainAssignment(first);
        const BinaryOperator *b = plainAssignment(second);
        if (!a || !b)
            return;
        const VarDecl *var = asVar(a->getLHS());
        if (!var || asVar(b->getLHS()) != var || var->getType().isVolatileQualified())
            return;
        if (refersTo(b->getRHS(), var))
            return;
        report(519, b->getOperatorLoc(), b->getSourceRange(),
               "'" + var->getNameAsString() + "' is assigned twice in a row; the value from line " +
                   std::to_string(lineOf(a->getExprLoc(), ctx)) + " is lost",
               ctx);
    }

    // V530: v.empty();  (meant v.clear())   std::remove(b, e, x);  (nothing is erased)
    void unusedResult(const Stmt *s, ASTContext &ctx)
    {
        const auto *call = dyn_cast_or_null<CallExpr>(asExprStmt(s));
        if (!call)
            return;

        if (const auto *member = dyn_cast<CXXMemberCallExpr>(call))
        {
            const CXXMethodDecl *method = member->getMethodDecl();
            if (method && method->getIdentifier() && method->getName() == "empty")
                report(530, member->getExprLoc(), member->getSourceRange(),
                       "the result of 'empty()' is not used; did you mean 'clear()'?", ctx);
            return;
        }

        const FunctionDecl *fn = call->getDirectCallee();
        if (!fn || !fn->getIdentifier() || !fn->isInStdNamespace())
            return;
        llvm::StringRef name = fn->getName();
        if (name == "remove" || name == "remove_if" || name == "unique")
            report(530, call->getExprLoc(), call->getSourceRange(),
                   "the result of 'std::" + name.str() +
                       "' is not used; elements are only moved, call erase() with the result",
                   ctx);
    }

    // V607: a == b;   x + 1;   -- computed and thrown away
    void noEffect(const Stmt *s, ASTContext &ctx)
    {
        const auto *bin = dyn_cast_or_null<BinaryOperator>(asExprStmt(s));
        if (!bin)
            return;
        if (bin->isComparisonOp() || bin->isAdditiveOp() || bin->isMultiplicativeOp() ||
            bin->isBitwiseOp() || bin->isShiftOp() || bin->isLogicalOp())
        {
            std::string hint = bin->getOpcode() == BO_EQ ? " (did you mean '='?)" : "";
            report(607, bin->getOperatorLoc(), bin->getSourceRange(),
                   "result of '" + bin->getOpcodeStr().str() + "' is not used" + hint, ctx);
        }
    }
}

namespace rules
{
    void onBlock(const CompoundStmt *block, ASTContext &ctx)
    {
        const Stmt *previous = nullptr;
        for (const Stmt *s : block->body())
        {
            if (previous)
                assignedTwice(previous, s, ctx);
            unusedResult(s, ctx);
            noEffect(s, ctx);
            previous = s;
        }
    }
}