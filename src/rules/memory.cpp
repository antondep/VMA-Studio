#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    std::string calleeName(const CallExpr *call)
    {
        const FunctionDecl *fn = call->getDirectCallee();
        if (!fn || !fn->getIdentifier())
            return "";
        return fn->getName().str();
    }

    // V575: memset(buf, sizeof(buf), 0)  -- fills 0 bytes
    void memsetZeroSize(const CallExpr *call, const std::string &name, ASTContext &ctx)
    {
        if (name != "memset" || call->getNumArgs() != 3)
            return;
        if (isZero(call->getArg(2)) && !isZero(call->getArg(1)))
            report(575, call->getArg(2)->getExprLoc(), call->getSourceRange(),
                   "memset is called with size 0; the value and size arguments are probably swapped", ctx);
    }

    // V579: memset(p, 0, sizeof(p)) where p is a pointer -- clears only 8 bytes
    void sizeofPointerAsSize(const CallExpr *call, const std::string &name, ASTContext &ctx)
    {
        static const char *const withSize[] = {"memset", "memcpy", "memmove", "memcmp",
                                               "strncpy", "strncmp", "strncat"};
        bool known = false;
        for (const char *n : withSize)
            known = known || name == n;
        if (!known || call->getNumArgs() != 3)
            return;

        const VarDecl *var = asVar(sizeofArg(call->getArg(2)));
        if (var && var->getType()->isPointerType())
            report(579, call->getArg(2)->getExprLoc(), call->getSourceRange(),
                   "sizeof('" + var->getNameAsString() + "') is the size of the pointer, not of the buffer it points to",
                   ctx);
    }
}

namespace rules
{
    void onCall(const CallExpr *call, ASTContext &ctx)
    {
        std::string name = calleeName(call);
        if (name.empty())
            return;
        memsetZeroSize(call, name, ctx);
        sizeofPointerAsSize(call, name, ctx);
    }

    // V611: int *p = new int[10]; delete p;
    void onDelete(const CXXDeleteExpr *del, ASTContext &ctx)
    {
        const VarDecl *var = asVar(del->getArgument());
        if (!var || !var->getInit())
            return;
        const auto *allocation = dyn_cast<CXXNewExpr>(var->getInit()->IgnoreParenImpCasts());
        if (!allocation || allocation->isArray() == del->isArrayForm())
            return;
        report(611, del->getBeginLoc(), del->getSourceRange(),
               allocation->isArray()
                   ? "memory allocated with 'new[]' is released with 'delete'; use 'delete[]'"
                   : "memory allocated with 'new' is released with 'delete[]'; use 'delete'",
               ctx);
    }
}