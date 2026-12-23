#include "codegen/generator.h"

namespace lbx::detail {
  void Generator::properties(const Node& n, const std::vector<const Node*>& props, bool& comma) {

    if (props.empty()) {
      return;
    }
    if (comma) {
      write(", ");
    }
    comma = true;
    if (props.size() == 1 && props.front()->value == "props") {
      emit(*props.front());
      return;
    }
    component(n, true);
    write("{");
    for (auto attr : props) {
      if (attr != props.front()) {
        write(", ");
      }
      locate(attr->range.begin.line);
      write(".");
      attribute(*attr, attr->value == "class" ? "classes" : attr->value);
      write(" = ");
      emit(*attr);
    }
    write("}");
  }

  void Generator::coreElement(const Node& n) {
    component(n);
    write("(");
    bool comma = false;
    std::vector<const Node*> props;
    for (const auto& child : n.children) {
      if (child.kind == Kind::attribute) {
        props.push_back(&child);
      }
    }
    properties(n, props, comma);
    for (const auto& child : n.children) {
      if (child.kind == Kind::comment || child.kind == Kind::attribute) {
        continue;
      }
      if (comma) {
        write(", ");
      }
      emit(child);
      comma = true;
    }
    write(")");
  }
}  // namespace lbx::detail
