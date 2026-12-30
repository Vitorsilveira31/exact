// contract/cli/src/shader.rs
#include "driver.h"

static void shader_canvas_attrs(struct ast_node_list *nodes,
                                void (*visit)(void *context, struct ast_attr_list *), void *context);

// The surface names taken so far, with the number of canvases of each name, and the errors.
struct shader_names {
    struct slice_size_map canvases;
    struct compile_error_list *errors;
};

// Names a canvas's surface by its `id`, and checks the canvas's own arguments.
static void shader_name_canvas(void *context, struct ast_attr_list *attrs) {
    struct shader_names *names = context;
    struct slice_option id = {};
    EACH (attr, *attrs)
        if (attr->value.kind == EXPR_STR && slice_is(attr->name, "id")) {
            id = (struct slice_option){true, attr->value.str.text};
            break;
        }
    struct slice canvas = id.some ? id.value : TEXT("shader");
    EACH (attr, *attrs) {
        if (!slice_is(attr->name, "surface") || attr->value.kind != EXPR_CALL)
            continue;
        struct expr *surface = &attr->value;
        if (!slice_equal(surface->call.name, SHADER))
            continue;
        surface->call.name = format("{}{}", surface->call.name, canvas);
        size_t *count = slice_size_map_entry(&names->canvases, canvas, nullptr);
        (*count)++;
        EACH (arg, surface->call.args) {
            struct slice why = {};
            if (!shader_check(arg, &why))
                PUSH(names->errors, modules_error(SHADER_ID, why, expr_span(arg)));
        }
        bool has_src = false;
        EACH (arg, surface->call.args)
            has_src |= arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "src");
        if (!has_src)
            PUSH(
                names->errors,
                modules_error(
                    SHADER_ID,
                    TEXT(
                        "`shader` needs `src`, a WGSL file under assets/: `shader(src=\"assets/fog.wgsl\")`"),
                    surface->call.span));
    }
}

// shader.rs:14-61
void shader_name_surfaces(struct ast_file *file, struct compile_error_list *errors) {
    struct shader_names names = {.errors = errors};
    EACH (component, file->components)
        shader_canvas_attrs(&component->view, shader_name_canvas, &names);
    EACH (component, file->components)
        EACH (reader, component->resources) {
            if (!slice_equal(reader->source, SURFACE_RECORD_SOURCE))
                continue;
            if (reader->args.count != 1 || reader->args.at[0].kind != EXPR_STR)
                continue;
            struct expr *arg = &reader->args.at[0];
            size_t *count = slice_size_map_get(names.canvases, arg->str.text);
            if (!count)
                continue;
            if (*count == 1)
                arg->str.text = format("{}{}", SHADER, arg->str.text);
            else
                PUSH(errors, modules_error(SHADER_ID,
                                           format("`exactSurface(\"{}\")` could read more than one shader "
                                                  "canvas: give each canvas an `id` of its own",
                                                  arg->str.text),
                                           reader->span));
        }
}

// shader.rs:63-74
static void shader_canvas_attrs(struct ast_node_list *nodes,
                                void (*visit)(void *context, struct ast_attr_list *), void *context) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "canvas"))
            visit(context, &node->element.attrs);
        EACH (list, ast_node_child_lists_mut(node))
            shader_canvas_attrs(*list, visit, context);
    }
}

// The rule for one of the surface's own arguments. The web build holds a computed number to
// its range when it knows the value, and the canvas when it is bound.
// shader.rs:78-106
bool shader_check(const struct expr *arg, struct slice *error) {
    if (arg->kind != EXPR_NAMED_ARG) {
        *error = TEXT("`shader` takes named arguments: write `src=\"assets/fog.wgsl\"`");
        return false;
    }
    struct slice name = arg->named_arg.name;
    const struct expr *value = arg->named_arg.value;
    struct f64_option number = {};
    if (value->kind == EXPR_NUMBER)
        number = (struct f64_option){true, value->number.value};
    else if (value->kind == EXPR_UNARY && value->unary.op == UN_OP_NEG
             && value->unary.operand->kind == EXPR_NUMBER)
        number = (struct f64_option){true, -value->unary.operand->number.value};
    bool literal = number.some || value->kind == EXPR_STR || value->kind == EXPR_BOOL;
    bool holds = false;
    struct slice expected = {};
    if (slice_is(name, "src")) {
        holds = value->kind == EXPR_STR && slice_starts(value->str.text, TEXT("assets/"));
        expected = TEXT("the literal path of a WGSL file under assets/");
    } else if (slice_is(name, "alphaMode")) {
        holds = value->kind == EXPR_STR && slice_in(value->str.text, "opaque", "premultiplied");
        expected = TEXT("\"opaque\" or \"premultiplied\", written as a literal");
    } else if (literal) {
        return surface_record_shader_number(name, number, error);
    } else {
        return true;
    }
    if (holds)
        return true;
    *error = format("{}: expected {}", name, expected);
    return false;
}
