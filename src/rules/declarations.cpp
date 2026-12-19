#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    const DeclRefExpr *findUse(const Stmt *s, const VarDecl *var)
    {
        if (!s || isa<UnaryExprOrTypeTraitExpr, LambdaExpr>(s))
            return nullptr;
        if (const auto *u = dyn_cast<UnaryOperator>(s); u && u->getOpcode() == UO_AddrOf)
            return nullptr;
        if (const auto *ref = dyn_cast<DeclRefExpr>(s); ref && ref->getDecl() == var)
            return ref;
        for (const Stmt *child : s->children())
            if (const DeclRefExpr *found = findUse(child, var))
                return found;
        return nullptr;
    }
}

namespace
{
    bool hasReturn(const Stmt *s)
    {
        if (!s || isa<LambdaExpr>(s))
            return false;
        if (isa<ReturnStmt>(s))
            return true;
        for (const Stmt *child : s->children())
            if (hasReturn(child))
                return true;
        return false;
    }

    bool endsWithThrow(const CompoundStmt *body)
    {
        if (body->body_empty())
            return false;
        const Expr *last = asExprStmt(body->body_back());
        if (!last)
            return false;
        if (isa<CXXThrowExpr>(last))
            return true;
        if (const auto *call = dyn_cast<CallExpr>(last))
            if (const FunctionDecl *fn = call->getDirectCallee())
                return fn->isNoReturn();
        return false;
    }
}

namespace rules
{
    void onVarDecl(const VarDecl *var, ASTContext &ctx)
    {
        if (isa<ParmVarDecl>(var) || !var->getInit())
            return;
        if (const DeclRefExpr *use = findUse(var->getInit(), var))
            report(573, use->getLocation(), var->getInit()->getSourceRange(),
                   "variable '" + var->getNameAsString() + "' is used in its own initialization", ctx);
    }

    void onFunction(const FunctionDecl *fn, ASTContext &ctx)
    {
        if (!fn->doesThisDeclarationHaveABody())
            return;
        const auto *body = dyn_cast_or_null<CompoundStmt>(fn->getBody());
        if (!body)
            return;

        // V591: int f() { x++; }  -- the caller gets an undefined value
        QualType ret = fn->getReturnType();
        if (!ret->isVoidType() && !ret->isUndeducedType() && !fn->isMain() && !fn->isNoReturn() &&
            !hasReturn(body) && !endsWithThrow(body))
            report(591, fn->getLocation(), fn->getNameInfo().getSourceRange(),
                   "non-void function '" + fn->getNameAsString() + "' has no 'return' statement", ctx);

        // V763: void f(int x) { x = 5; ... }  -- the argument is never used
        if (body->body_empty())
            return;
        const auto *assign = dyn_cast_or_null<BinaryOperator>(asExprStmt(body->body_front()));
        if (!assign || assign->getOpcode() != BO_Assign)
            return;
        const auto *param = dyn_cast_or_null<ParmVarDecl>(asVar(assign->getLHS()));
        if (param && !param->getType()->isReferenceType() && !refersTo(assign->getRHS(), param))
            report(763, assign->getOperatorLoc(), assign->getSourceRange(),
                   "parameter '" + param->getNameAsString() +
                       "' is overwritten before it is used; the passed value is lost",
                   ctx);
    }
}