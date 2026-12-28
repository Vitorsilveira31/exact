//! Whether two expressions are the same, or one the negation of the other, wherever they are written.

use crate::ast::{BinOp, Expr, UnOp};

/// Whether exactly one of `a` and `b` holds: `x` and `!x`, or `x == y` and `x != y`.
pub fn complements(a: &Expr, b: &Expr) -> bool {
    if matches!(a, Expr::Unary(UnOp::Not, x, _) if same(x, b))
        || matches!(b, Expr::Unary(UnOp::Not, x, _) if same(a, x))
    {
        return true;
    }
    match (a, b) {
        (Expr::Binary(aop, al, ar, _), Expr::Binary(bop, bl, br, _))
            if matches!((aop, bop), (BinOp::Eq, BinOp::Ne) | (BinOp::Ne, BinOp::Eq)) =>
        {
            same(al, bl) && same(ar, br)
        }
        _ => false,
    }
}

/// Compare simple predicates without their source spans. Unrecognised forms
/// stay quiet; this does not try to prove arbitrary expressions equivalent.
pub fn same(a: &Expr, b: &Expr) -> bool {
    match (a, b) {
        (Expr::Ident(a, _), Expr::Ident(b, _)) | (Expr::Str(a, _), Expr::Str(b, _)) => a == b,
        (Expr::Number(a, _), Expr::Number(b, _)) => a == b,
        (Expr::Bool(a, _), Expr::Bool(b, _)) => a == b,
        (Expr::None(_), Expr::None(_)) => true,
        (Expr::Some(a, _), Expr::Some(b, _)) => same(a, b),
        (Expr::List(a, _), Expr::List(b, _)) => {
            a.len() == b.len() && a.iter().zip(b).all(|(a, b)| same(a, b))
        }
        (Expr::Ternary(ac, at, af, _), Expr::Ternary(bc, bt, bf, _)) => {
            same(ac, bc) && same(at, bt) && same(af, bf)
        }
        (Expr::Member(a, af, _), Expr::Member(b, bf, _)) => af == bf && same(a, b),
        (Expr::Unary(ao, a, _), Expr::Unary(bo, b, _)) => ao == bo && same(a, b),
        (Expr::Binary(ao, al, ar, _), Expr::Binary(bo, bl, br, _)) => {
            ao == bo && same(al, bl) && same(ar, br)
        }
        (Expr::Call(an, aa, _), Expr::Call(bn, ba, _)) => {
            an == bn && aa.len() == ba.len() && aa.iter().zip(ba).all(|(a, b)| same(a, b))
        }
        // Copies of one inlined derive have the same spans too.
        _ => a == b,
    }
}
