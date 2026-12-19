#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/Attr.h>
#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    bool endsFlow(const Stmt *s)
    {
        if (!s)
            return false;
        if (isa<BreakStmt, ReturnStmt, ContinueStmt, GotoStmt, CXXThrowExpr>(s))
            return true;
        if (const auto *block = dyn_cast<CompoundStmt>(s))
            return !block->body_empty() && endsFlow(block->body_back());
        if (const auto *attributed = dyn_cast<AttributedStmt>(s))
        {
            for (const Attr *a : attributed->getAttrs())
                if (isa<FallThroughAttr>(a))
                    return true;
            return endsFlow(attributed->getSubStmt());
        }
        if (const auto *branch = dyn_cast<IfStmt>(s))
            return branch->getElse() && endsFlow(branch->getThen()) && endsFlow(branch->getElse());
        if (const auto *call = dyn_cast<CallExpr>(s))
            if (const FunctionDecl *fn = call->getDirectCallee())
                return fn->isNoReturn();
        return false;
    }

    const Stmt *caseBody(const SwitchCase *c)
    {
        const Stmt *s = c->getSubStmt();
        while (const auto *inner = dyn_cast_or_null<SwitchCase>(s))
            s = inner->getSubStmt();
        return s;
    }

    bool isHarmlessDeclaration(const Stmt *s)
    {
        const auto *decl = dyn_cast<DeclStmt>(s);
        if (!decl)
            return false;
        for (const Decl *d : decl->decls())
            if (const auto *v = dyn_cast<VarDecl>(d); v && v->hasInit())
                return false;
        return true;
    }
}

namespace rules
{
    void onSwitch(const SwitchStmt *stmt, ASTContext &ctx)
    {
        const auto *body = dyn_cast_or_null<CompoundStmt>(stmt->getBody());
        if (!body || body->body_empty())
            return;

        // V622: switch (x) { foo(); case 1: ... }
        const Stmt *first = body->body_front();
        if (!isa<SwitchCase>(first) && !isHarmlessDeclaration(first))
            report(622, first->getBeginLoc(), first->getSourceRange(),
                   "this statement is before the first 'case' label and is never executed", ctx);

        // V796: case 1: x = 1;  case 2: ...   (no break between them)
        bool inCase = false;
        bool hasCode = false;
        bool terminated = false;
        for (const Stmt *s : body->body())
        {
            if (const auto *label = dyn_cast<SwitchCase>(s))
            {
                if (inCase && hasCode && !terminated)
                    report(796, label->getKeywordLoc(),
                           SourceRange(label->getKeywordLoc(), label->getColonLoc()),
                           "possibly missing 'break': the previous case falls through into this one", ctx);

                const Stmt *code = caseBody(label);
                inCase = true;
                hasCode = code && !isa<NullStmt>(code);
                terminated = endsFlow(code);
            }
            else if (inCase)
            {
                hasCode = true;
                terminated = endsFlow(s);
            }
        }
    }
}