---
layout: default
title: Operator overloading
nav_order: 10
description: "Operator overloading"
parent: Documentation
permalink: docs/operators-and-overloads
---

# Operator overloading
{: .no_toc }

## Table of contents
{: .no_toc .text-delta }

1. TOC
{:toc}

---

Classes can customize the behaviour of most operators by declaring a method that uses the operator
itself as its name:

<pre class='runnable-snippet'>
class Vector
    construct(x, y)
        this.x, this.y = x, y
    end

    fun +(other)
        return Vector(this.x + other.x, this.y + other.y)
    end

    fun *(scalar)
        return Vector(this.x * scalar, this.y * scalar)
    end

    fun -()
        return Vector(-this.x, -this.y)
    end

    fun ==(other)
        return this.x == other.x and this.y == other.y
    end

    fun ##()
        return "Vector(" + ##this.x + ", " + ##this.y + ")"
    end
end

var position, velocity = Vector(1, 2), Vector(3, 4)
print(position + velocity * 2)
print(-position, position == Vector(1, 2))
</pre>

Operator methods can also be declared as `native`, e.g. `native +(other)`.

Unlike regular methods, operator methods cannot be accessed with the dot syntax (`vector.+` is not
valid): they are only invoked through the operator they overload.

## Overloadable operators

| Declaration | Overloads | Arguments |
|:---|:---|:---|
| `fun +(o)` `fun -(o)` `fun *(o)` `fun /(o)` `fun %(o)` `fun ^(o)` | Arithmetic: `x + o`, ... | 1 |
| `fun &(o)` `fun |(o)` `fun ~(o)` `fun <<(o)` `fun >>(o)` | Bitwise: `x & o`, ... | 1 |
| `fun ==(o)` `fun <(o)` `fun <=(o)` `fun >(o)` `fun >=(o)` | Comparison: `x == o`, ... | 1 |
| `fun -()` `fun ~()` | Unary negation and complement: `-x`, `~x` | 0 |
| `fun #()` | Length: `#x` | 0 |
| `fun ##()` | String conversion: `##x`, also used by `print` and string formatting | 0 |
| `fun [](i)` | Subscript: `x[i]` | 1 |
| `fun []=(i, v)` | Subscript assignment: `x[i] = v` | 2 |

`-` and `~` are both unary and binary operators: the arity of the method selects which one is being
overloaded. Operator methods must take exactly the number of arguments shown above, and they cannot
have default or variadic arguments.

`!=` is always computed as the negation of `==`, and `!`, `and`, `or`, `is` and `in` cannot be
overloaded.

## Reverse operators

When the left operand of a binary operator doesn't overload it, **J\*** tries the *reverse* method
on the right operand, with the left operand as its argument. A reverse method is declared by
prefixing the operator with `r`:

<pre class='runnable-snippet'>
class Meters
    construct(value)
        this.value = value
    end

    fun *(n)
        return Meters(this.value * n)
    end

    // Called for `n * meters`, as numbers don't know how to multiply by `Meters`
    fun r*(n)
        return this * n
    end

    fun ##()
        return ##this.value + "m"
    end
end

print(Meters(3) * 2, 2 * Meters(3))
</pre>

Reverse methods exist for all arithmetic and bitwise operators: `r+`, `r-`, `r*`, `r/`, `r%`, `r^`,
`r&`, `r|`, `r~`, `r<<` and `r>>`. The `r` must be directly followed by the operator, with no space
in between.

Ordering comparisons have no `r` form, as they are *mirrored* instead: when the left operand doesn't
overload `<`, `a < b` is evaluated as `b > a`, and likewise `<=` falls back to `>=` (and vice versa).
`==` is never mirrored, so `null == value` or `1 == value` never call `value`'s `==`:

<pre class='runnable-snippet'>
class Version
    construct(major) this.major = major end
    fun <(other) return this.major < other end
    fun >(other) return this.major > other end
end

// `Number` doesn't know about `Version`, so these call `Version.>` and `Version.<`
print(1 < Version(2), 3 > Version(2))
</pre>

## Calling the parent implementation

Since operator methods can't be accessed with the dot syntax, a subclass that overrides an
operator delegates to its parent's implementation with a bare `super` call, which invokes the
parent's version of the method currently being executed:

<pre class='runnable-snippet'>
class Point
    construct(x, y)
        this.x, this.y = x, y
    end

    fun ==(other)
        return this.x == other.x and this.y == other.y
    end

    fun ##()
        return "(" + ##this.x + ", " + ##this.y + ")"
    end
end

class ColoredPoint is Point
    construct(x, y, color)
        super(x, y)
        this.color = color
    end

    fun ==(other)
        return super(other) and this.color == other.color
    end

    fun ##()
        return super() + " " + this.color
    end
end

var red, blue = ColoredPoint(1, 2, "red"), ColoredPoint(1, 2, "blue")
print(red, red == ColoredPoint(1, 2, "red"), red == blue)
</pre>

## Hashing

Values used as [table](tables) keys must also implement `__hash__`, which returns a number,
consistently with `==`: two values that compare equal must have the same hash.
