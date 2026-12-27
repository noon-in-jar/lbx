#include "codegen/generator.h"
#include "frontend/scanner.h"
#include "rules.h"

#include <algorithm>
#include <array>

namespace lbx {
  Node Scanner::styleDeclaration(bool restricted, int depth) {
    auto token = pos;
    advance(6);
    if (restricted || !blanks()) {
      error(token, "expected unconditional @style declaration before markup");
    }
    bool local = take("scoped");
    if (local && !blanks()) {
      error(token, "expected whitespace after scoped");
    }
    if (depth && !local) {
      error(token, "local @style requires scoped");
    }
    if (!take("\"")) {
      error(token, "expected quoted stylesheet URI");
    }
    auto begin = pos;
    while (!done() && peek() != '"' && peek() != '\n' && peek() != '\r') {
      advance();
    }
    auto uri = slice(begin);
    auto sep = uri.find("://");
    if (!take("\"") || sep == 0 || sep == uri.npos || sep + 3 == uri.size() || !initial(uri[0])
      || uri[0] == '_'
      || uri.substr(0, sep).find_first_not_of(
           "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+.-")
        != uri.npos
      || uri.contains('\\')) {
      error(token, "expected absolute stylesheet resource URI");
    }
    blanks();
    if (!take(";")) {
      error(token, "expected ';' after stylesheet URI");
    }

    return {local ? Kind::scopedStyle : Kind::style, {token, pos}, uri};
  }

  namespace detail {
    bool documentFactory(std::string_view name, std::string_view base) {
      constexpr std::string_view api = "::ladybyte::ui::declarative::";
      constexpr auto qualified = api.substr(2);
      return name == base || (name.starts_with(api) && name.substr(api.size()) == base)
        || (name.starts_with(qualified) && name.substr(qualified.size()) == base);
    }
    bool documentText(std::string_view name) {
      for (std::string_view n : {"H1", "H2", "H3", "H4", "H5", "H6", "P", "Pre", "Blockquote", "Legend", "Output"})
        if (documentFactory(name, n)) return true;
      return false;
    }
    bool documentVoid(std::string_view name) {
      return documentFactory(name, "Br") || documentFactory(name, "Hr");
    }

    bool richTextRoot(std::string_view name) {
      return documentText(name) || documentFactory(name, "Label");
    }
    bool inlineTag(std::string_view name) {
      for (std::string_view base : {"Strong", "Em", "B", "I", "Code", "Kbd", "Samp",
        "Small", "Sub", "Sup", "Span", "Br", "Abbr", "Bdi", "Bdo", "Cite", "Data",
        "Dfn", "Mark", "Q", "S", "Time", "U", "Var", "Ins", "Del", "Wbr", "Ruby", "Rt", "Rp", "A"})
        if (documentFactory(name, base)) return true;
      return false;
    }

    bool methodAttribute(Profile profile, std::string_view name) {
      if (profile != Profile::ladybyte) {
        return false;
      }
      return name == "key" || name.starts_with("on:") || name == "bind:text"
        || name == "bind:enabled" || name == "bind:visible" || name == "bind:value"
        || name == "bind:open" || name == "bind:checked" || name == "bind:selectedIndex";
    }

    bool styleChild(const Node& child) {
      return child.kind == Kind::element && documentFactory(child.value, "Style");
    }

    bool scopedStyleChild(const Node& parent, const Node& child) {
      return !documentFactory(parent.value, "Head") && styleChild(child);
    }

    // A Menu containing literal list items (or an empty Menu) is HTML-style;
    // expression-only Menus are deliberately kept as legacy factories because
    // expressions historically supplied titles/items. Use ListMenu for dynamic
    // list content or when the intended kind is otherwise ambiguous.
    bool semanticMenu(const Node& n) {
      if (!documentFactory(n.value, "Menu")) return false;
      bool directItem = false, expression = false;
      for (const auto& child : n.children) {
        if (child.kind == Kind::attribute && child.value == "title") return false;
        if (child.kind == Kind::element) {
          if (documentFactory(child.value, "MenuItem") || documentFactory(child.value, "Separator") ||
              documentFactory(child.value, "Menu")) return false;
          if (documentFactory(child.value, "Li")) directItem = true;
        }
        if (child.kind == Kind::expression || child.kind == Kind::text || child.kind == Kind::fragment)
          expression = true;
      }
      return directItem || !expression;
    }

    bool choiceMetadata(std::string_view name) {
      return documentFactory(name, "Option") || documentFactory(name, "Optgroup") ||
        documentFactory(name, "Datalist");
    }

    bool scopedVisualRoot(std::string_view name) {
      // Style belongs to the actual returned UI root, not to an opaque
      // custom factory invocation (which may already establish its scope).
      for (std::string_view base : {"Panel", "Toolbar", "Label", "Button", "CheckBox",
        "RadioButton", "Switch", "TextInput", "TextArea", "Image", "Picture", "Canvas",
        "Slider", "ProgressBar", "SpinBox", "ComboBox", "Select", "ScrollBar",
        "FileInput", "ColorPicker", "DatePicker", "FocusScope", "Portal", "Popup", "Popover", "Dialog", "Div", "Span", "Address",
        "Article", "Aside", "Footer", "Header", "Hgroup", "Main", "Nav",
        "Section", "Search", "Figure", "Figcaption", "Window", "Body",
        "Ul", "Ol", "Li", "ListMenu", "Dl", "Dt", "Dd", "Form", "Fieldset", "Meter", "Table", "Caption", "Colgroup", "Col", "Thead", "Tbody", "Tfoot", "Tr", "Th", "Td", "Details", "Summary"})
        if (documentFactory(name, base)) return true;
      return documentText(name) || documentVoid(name);
    }

    void validateLadybyte(const Node& element, const std::set<std::string>& seen) {
      if (element.inlineMarkup) {
        const auto is = [&](std::string_view tag) { return documentFactory(element.value, tag); };
        const auto empty = is("Br") || is("Wbr");
        for (const auto& child : element.children) {
          if (child.kind == Kind::comment) continue;
          if (child.kind == Kind::attribute) {
            const auto& key = child.value;
            bool allowed = key == "class" || key == "id" || key == "style" || (is("A") && key == "href") || (is("Abbr") && key == "title") || (is("Data") && key == "value")
              || ((is("Time") || is("Ins") || is("Del")) && key == "datetime")
              || ((is("Q") || is("Ins") || is("Del")) && key == "cite")
              || ((is("Bdi") || is("Bdo")) && key == "dir");
            if (!allowed || child.children.front().kind == Kind::boolean)
              throw Diagnostic{child.range, "Unsupported inline attribute", "LBX1004"};
            if (key == "dir" && child.children.front().kind == Kind::string) {
              const auto& value = child.children.front().value;
              if (value != "ltr" && value != "rtl" && !(is("Bdi") && value == "auto"))
                throw Diagnostic{child.range, "Invalid inline direction", "LBX1004"};
            }
          } else if (empty || (child.kind != Kind::text && child.kind != Kind::expression && !child.inlineMarkup))
            throw Diagnostic{child.range, "Expected inline text, expression or formatting; Br and Wbr are empty", "LBX1004"};
        }
        const auto annotation = [](const Node& n) {
          return n.inlineMarkup && (documentFactory(n.value, "Rt") || documentFactory(n.value, "Rp"));
        };
        if (!is("Ruby")) {
          for (const auto& child : element.children)
            if (annotation(child))
              throw Diagnostic{child.range, "Rt and Rp are direct children of Ruby", "LBX1004"};
        } else {
          bool base = false, annotated = false, openingRp = false, closingRp = false, justAnnotated = false;
          const auto validRow = [&](const auto& self, const Node& n) -> bool {
            if (n.inlineMarkup && (documentFactory(n.value, "Ruby") ||
                  documentFactory(n.value, "Rt") || documentFactory(n.value, "Rp") ||
                  documentFactory(n.value, "Br") || documentFactory(n.value, "Wbr") || documentFactory(n.value, "A"))) return false;
            return std::ranges::all_of(n.children, [&](const auto& child) { return self(self, child); });
          };
          for (const auto& child : element.children) {
            if (child.kind == Kind::attribute || child.kind == Kind::comment) continue;
            if (annotation(child)) {
              if (!std::ranges::all_of(child.children, [&](const auto& item) { return validRow(validRow, item); }))
                throw Diagnostic{child.range, "A ruby annotation requires single-line phrasing content", "LBX1004"};
              if (documentFactory(child.value, "Rt")) {
                if (!base) throw Diagnostic{child.range, "Rt requires a preceding ruby base", "LBX1004"};
                annotated = justAnnotated = true;
                base = openingRp = closingRp = false;
              } else if (base && !openingRp) openingRp = true;
              else if (justAnnotated && !closingRp) closingRp = true;
              else throw Diagnostic{child.range, "Rp must delimit an Rt annotation", "LBX1004"};
            } else {
              const bool whitespace = child.kind == Kind::text &&
                child.value.find_first_not_of(" \t\n\r\f") == std::string::npos;
              if (whitespace && (openingRp || justAnnotated)) continue;
              if (openingRp || !validRow(validRow, child))
                throw Diagnostic{child.range, "Ruby requires single-line phrasing content and Rt annotations", "LBX1004"};
              if (!whitespace) base = true;
              justAnnotated = false;
            }
          }
          if (openingRp || !annotated)
            throw Diagnostic{element.range, "Ruby requires an Rt annotation", "LBX1004"};
        }
        if (is("A")) {
          if (!seen.contains("href")) throw Diagnostic{element.range, "A requires href", "LBX1004"};
          const auto nestedAnchor = [&](auto&& recurse, const Node& n) -> bool {
            for (const auto& child : n.children)
              if ((child.inlineMarkup && documentFactory(child.value, "A")) || recurse(recurse, child))
                return true;
            return false;
          };
          if (nestedAnchor(nestedAnchor, element))
            throw Diagnostic{element.range, "Nested inline anchors are not allowed", "LBX1004"};
        }
        if (is("Bdo") && !seen.contains("dir"))
          throw Diagnostic{element.range, "Bdo requires dir=ltr or dir=rtl", "LBX1004"};
        return;
      }
      for (const auto& child : element.children) {
        if (!scopedStyleChild(element, child)) continue;
        // Inline styles are attached to a tangible component root. No dynamic
        // expressions or attributes; use the existing Head form for those.
        if ((!scopedVisualRoot(element.value) && !semanticMenu(element)) || std::ranges::any_of(child.children, [](const auto& item) { return item.kind != Kind::text; }))
          throw Diagnostic{child.range, "Scoped Style requires a component root and literal CSS text", "LBX1004"};
      }
      if (richTextRoot(element.value) || documentVoid(element.value)) {
        for (auto& child : element.children) {
          if (child.kind == Kind::attribute || child.kind == Kind::comment || scopedStyleChild(element, child)) continue;
          if (child.inlineMarkup && (documentFactory(child.value, "Rt") || documentFactory(child.value, "Rp")))
            throw Diagnostic{child.range, "Rt and Rp are direct children of Ruby", "LBX1004"};
          if (documentVoid(element.value) || (child.kind != Kind::text && child.kind != Kind::expression && !child.inlineMarkup))
            throw Diagnostic{child.range, "Expected text or supported inline formatting; widgets are not inline text", "LBX1004"};
        }
      }
      auto is = [&](std::string_view tag) { return documentFactory(element.value, tag); };
      if (is("Source")) {
        if(!seen.contains("srcset") && !seen.contains("source"))
          throw Diagnostic{element.range,"Source requires srcset","LBX1004"};
        if(seen.contains("srcset") && seen.contains("source"))
          throw Diagnostic{element.range,"Supply srcset or source, not both","LBX1004"};
        for(const auto& child:element.children) {
          if(child.kind==Kind::comment)continue;
          if(child.kind!=Kind::attribute || (child.value!="srcset"&&child.value!="source"&&child.value!="media"&&child.value!="sizes"&&child.value!="type") || child.children.front().kind==Kind::boolean)
            throw Diagnostic{child.range,"Source accepts only srcset, media, sizes and type attributes","LBX1004"};
        }
      }
      for(const auto& child:element.children)
        if(child.kind==Kind::element && documentFactory(child.value,"Source") && !is("Picture"))
          throw Diagnostic{child.range,"Source requires a Picture parent","LBX1004"};
      if(is("Picture")) {
        for(const auto& child:element.children) {
          if(child.kind==Kind::comment || child.kind==Kind::attribute || scopedStyleChild(element,child))continue;
          if(seen.contains("sources"))
            throw Diagnostic{child.range,"Provide Picture sources as attributes or children, not both","LBX1004"};
          if(child.kind!=Kind::expression && (child.kind!=Kind::element || !documentFactory(child.value,"Source")))
            throw Diagnostic{child.range,"Picture accepts Source children; use src or source for the fallback image","LBX1004"};
        }
      }
      if (choiceMetadata(element.value)) {
        for (const auto& child : element.children) {
          if (child.kind == Kind::comment) continue;
          if (child.kind == Kind::attribute) {
            const bool allowed = is("Option") ? (child.value == "value" || child.value == "disabled")
              : is("Optgroup") ? (child.value == "label" || child.value == "disabled") : false;
            if (!allowed) throw Diagnostic{child.range, "Unsupported contextual option attribute", "LBX1004"};
          } else if (is("Option")) {
            if (child.kind != Kind::text && child.kind != Kind::expression)
              throw Diagnostic{child.range, "Option accepts text only", "LBX1004"};
          } else if (child.kind != Kind::expression &&
              (child.kind != Kind::element || !documentFactory(child.value, "Option")))
            throw Diagnostic{child.range, "Optgroup and Datalist accept Option children", "LBX1004"};
        }
      }
      for (const auto& child : element.children) {
        if (child.kind != Kind::element || !choiceMetadata(child.value)) continue;
        const bool valid = documentFactory(child.value, "Datalist") ? is("TextInput")
          : documentFactory(child.value, "Optgroup") ? (is("Select") || is("ComboBox"))
          : (is("Select") || is("ComboBox") || is("Optgroup") || is("Datalist"));
        if (!valid)
          throw Diagnostic{child.range, "Option, Optgroup and Datalist require a compatible parent control", "LBX1004"};
      }
      if (is("TextInput")) {
        int count = 0;
        for (const auto& child : element.children)
          if (child.kind == Kind::element && documentFactory(child.value, "Datalist")) ++count;
        if (count > 1 || (count && seen.contains("suggestions")))
          throw Diagnostic{element.range, "TextInput accepts one Datalist", "LBX1004"};
      }
      if ((is("Select") || is("ComboBox")) && (seen.contains("items") || seen.contains("options"))) {
        for (const auto& child : element.children)
          if (child.kind == Kind::element && choiceMetadata(child.value))
            throw Diagnostic{child.range, "Supply choices as attributes or children, not both", "LBX1004"};
      }
      if (is("Ul") || is("Ol") || is("ListMenu") || is("Dl") || semanticMenu(element)) {
        for (const auto& child : element.children) {
          if (child.kind == Kind::attribute || child.kind == Kind::comment || scopedStyleChild(element, child)) continue;
          if (child.kind == Kind::expression || child.kind == Kind::fragment) continue;
          if (child.kind == Kind::text)
            throw Diagnostic{child.range, "List content must be wrapped in list members", "LBX1004"};
          // An expression or an opaque application component may return a member;
          // validate it during retained-tree placement, not by inspecting its name.
          bool allowed = is("Dl")
            ? (documentFactory(child.value, "Dt") || documentFactory(child.value, "Dd"))
            : documentFactory(child.value, "Li");
          if (!allowed && (scopedVisualRoot(child.value) || semanticMenu(child)))
            throw Diagnostic{child.range, "Invalid semantic list member", "LBX1004"};
        }
      }
      const auto tableTag = [&](std::string_view name, std::string_view tag) { return documentFactory(name,tag); };
      const auto tableMember = [&](std::string_view name) {
        for(auto tag : {"Caption","Colgroup","Col","Thead","Tbody","Tfoot","Tr","Th","Td"})
          if(tableTag(name,tag)) return true;
        return false;
      };
      if (is("Td") || is("Th") || is("Col") || is("Colgroup")) {
        for (const auto& attr : element.children) {
          if (attr.kind != Kind::attribute) continue;
          if (attr.value == "rowspan") throw Diagnostic{attr.range,"Table rowspan is not supported by the native fixed-track model","LBX1004"};
          const bool span = (attr.value == "colspan" && (is("Td")||is("Th"))) ||
            (attr.value=="span" && (is("Col")||is("Colgroup")));
          if (span && attr.children.front().kind != Kind::expression) {
            const auto& value=attr.children.front().value;
            if (value.empty() || value.size()>4 || !std::ranges::all_of(value,[](char c){return c>='0'&&c<='9';}))
              throw Diagnostic{attr.range,"Table span must be an integer from 1 to 1000","LBX1004"};
            int n=0; for(char c:value) n=n*10+c-'0';
            if(n<1||n>1000) throw Diagnostic{attr.range,"Table span must be an integer from 1 to 1000","LBX1004"};
          }
        }
      }
      const bool section=is("Thead")||is("Tbody")||is("Tfoot");
      const bool restricted=is("Table")||is("Colgroup")||is("Col")||section||is("Tr");
      int phase=0; bool caption=false,head=false,foot=false,direct=false,body=false;
      for(const auto& child:element.children) {
        if(child.kind==Kind::attribute||child.kind==Kind::comment||scopedStyleChild(element,child)) continue;
        if(child.kind==Kind::expression||child.kind==Kind::fragment) {
          if(is("Col")) throw Diagnostic{child.range,"Col cannot contain children","LBX1004"};
          continue;
        }
        if(child.kind==Kind::text && restricted)
          throw Diagnostic{child.range,"Table content requires semantic children","LBX1004"};
        if(child.kind!=Kind::element) continue;
        const auto c=[&](std::string_view tag){return tableTag(child.value,tag);};
        bool valid=true;
        if(is("Table")) {
          if(c("Caption")) {valid=!caption&&phase==0;caption=true;}
          else if(c("Colgroup")) {valid=phase<=1;phase=1;}
          else if(c("Thead")) {valid=!head&&phase<=2;head=true;phase=2;}
          else if(c("Tbody")) {valid=!direct&&phase<=3;body=true;phase=3;}
          else if(c("Tr")) {valid=!body&&phase<=3;direct=true;phase=3;}
          else if(c("Tfoot")) {valid=!foot;foot=true;phase=4;}
          else valid=!scopedVisualRoot(child.value)&&!tableMember(child.value);
        } else if(is("Colgroup")) valid=c("Col")||(!scopedVisualRoot(child.value)&&!tableMember(child.value));
        else if(is("Col")) valid=false;
        else if(section) valid=c("Tr")||(!scopedVisualRoot(child.value)&&!tableMember(child.value));
        else if(is("Tr")) valid=c("Th")||c("Td")||(!scopedVisualRoot(child.value)&&!tableMember(child.value));
        else if(tableMember(child.value)) valid=false;
        if(!valid) throw Diagnostic{child.range,"Invalid table parent, child or order","LBX1004"};
      }
      if (is("Summary")) {
        for(const auto& child:element.children)
          if(child.kind!=Kind::attribute && child.kind!=Kind::comment && child.kind!=Kind::text && child.kind!=Kind::expression)
            throw Diagnostic{child.range,"Summary accepts text only","LBX1004"};
      }
      bool firstDisclosureChild=true;
      for(const auto& child:element.children) {
        if(child.kind==Kind::attribute||child.kind==Kind::comment||scopedStyleChild(element,child)) continue;
        if(child.kind==Kind::element && documentFactory(child.value,"Summary") && (!is("Details")||!firstDisclosureChild))
          throw Diagnostic{child.range,"Summary must be first in Details","LBX1004"};
        firstDisclosureChild=false;
      }
      if (is("Form")) {
        const auto nested = [&](auto&& recurse, const Node& n) -> bool {
          for (const auto& child : n.children)
            if (child.kind == Kind::element && (documentFactory(child.value, "Form") || recurse(recurse,child))) return true;
          return false;
        };
        if (nested(nested,element)) throw Diagnostic{element.range, "Forms cannot nest", "LBX1004"};
      }
      if (is("Fieldset")) {
        bool first = true;
        for (const auto& child : element.children) {
          if (child.kind == Kind::attribute || child.kind == Kind::comment || scopedStyleChild(element, child)) continue;
          if (!first && child.kind == Kind::element && documentFactory(child.value, "Legend"))
            throw Diagnostic{child.range, "Legend must be the first child of Fieldset", "LBX1004"};
          first = false;
        }
      }
      if (documentFactory(element.value, "Window")) {
        bool body = false;
        for (const auto& child : element.children) {
          if (child.kind == Kind::attribute || child.kind == Kind::comment || scopedStyleChild(element, child)) continue;
          if (body || child.kind != Kind::element || !documentFactory(child.value, "Body"))
            throw Diagnostic{child.range, "Window accepts a single Body child", "LBX1004"};
          body = true;
        }
      }
      for (auto& key : seen) {
        if (key.starts_with("bind:") && seen.contains(key.substr(5))) {
          throw Diagnostic{element.range, "conflicting binding " + key, "LBX1004"};
        }
      }
      if ((element.value == "Label" || element.value == "Button" || element.value == "CheckBox"
            || element.value == "RadioButton" || element.value == "Switch" || documentText(element.value))
        && (seen.contains("text") || seen.contains("bind:text"))) {
        for (auto& child : element.children) {
          if (child.kind != Kind::attribute && child.kind != Kind::comment && !scopedStyleChild(element, child)) {
            throw Diagnostic{child.range, "text supplied as both attribute and child", "LBX1004"};
          }
        }
      }
    }

    constexpr std::string_view api = "::ladybyte::ui::declarative::";

    // Match only the unqualified or framework-qualified factory name.
    // Other namespaces may have their own Header, Main, Section, etc.
    bool semanticContainer(std::string_view name, std::string_view base) {
      static constexpr std::array<std::string_view, 36> names{
        "Div", "Span", "Address", "Article", "Aside", "Footer", "Header",
        "Hgroup", "Main", "Nav", "Section", "Search", "Figure", "Figcaption", "Window", "Body",
        "Ul", "Ol", "Li", "ListMenu", "Dl", "Dt", "Dd", "Form", "Fieldset", "Table", "Caption", "Colgroup", "Col", "Thead", "Tbody", "Tfoot", "Tr", "Th", "Td", "Details"
      };
      constexpr auto qualified = api.substr(2);
      return (name == base || (name.starts_with(api) && name.substr(api.size()) == base)
        || (name.starts_with(qualified) && name.substr(qualified.size()) == base))
        && std::ranges::find(names, base) != names.end();
    }

    bool metadataElement(std::string_view name) {
      auto base = name;
      if (auto colon = base.rfind(':'); colon != base.npos)
        base.remove_prefix(colon + 1);
      constexpr auto qualified = api.substr(2);
      static constexpr std::array<std::string_view, 6> names{
        "Head", "Title", "Meta", "Link", "Style", "Base"
      };
      return (name == base || (name.starts_with(api) && name.substr(api.size()) == base)
        || (name.starts_with(qualified) && name.substr(qualified.size()) == base))
        && std::ranges::find(names, base) != names.end();
    }

    void Generator::ladybyteElement(const Node& n, bool menuChild) {
      const bool inlineScope = std::ranges::any_of(n.children, [&](const auto& child) {
        return scopedStyleChild(n, child);
      });
      if (metadataElement(n.value) || choiceMetadata(n.value) || (n.globals.empty() && n.scoped.empty() && !inlineScope)) {
        element(n, menuChild);
      } else {
        write(api);
        write("withStyles(");
        auto previous = inScope;
        inScope = previous || !n.scoped.empty() || inlineScope;
        element(n, menuChild);
        inScope = previous;
        for (auto list : {&n.globals, &n.scoped}) {
          write(", {");
          for (auto& uri : *list) {
            write(quote(uri));
            write(",");
          }
          if (list == &n.scoped) {
            for (const auto& child : n.children) {
              if (!scopedStyleChild(n, child)) continue;
              write(api);
              write("inlineStyleSource(");
              if (child.children.empty()) write("\"\"");
              else emit(child.children.front());
              write("),");
            }
          }
          write("}");
        }
        write(")");
      }
    }

    void Generator::richChild(const Node& child) {
      if (!child.inlineMarkup) {
        emit(child);
        return;
      }
      auto base = std::string_view(child.value);
      if (auto colon = base.rfind(':'); colon != base.npos) base.remove_prefix(colon + 1);
      write("::ladybyte::core::RichText::mark(::ladybyte::core::InlineTag::");
      write(base);
      write(", ::ladybyte::core::RichText::join(");
      bool comma = false;
      for (const auto& item : child.children) {
        if (item.kind == Kind::comment || item.kind == Kind::attribute) continue;
        if (comma) write(", ");
        comma = true;
        richChild(item);
      }
      write("), {");
      comma = false;
      for (const auto& item : child.children) {
        if (item.kind != Kind::attribute) continue;
        if (comma) write(", ");
        comma = true;
        write("{\""); write(item.value); write("\", ::std::string(");
        emit(item.children.front()); write(")}");
      }
      write("})");
    }

    void Generator::element(const Node& n, bool menuChild) {
      const auto& name = n.value;
      // Only the Ladybyte profile recognizes widget names.
      std::string_view base = name;
      if (auto colon = base.rfind(':'); colon != base.npos) {
        base.remove_prefix(colon + 1);
      }
      bool fragment = n.kind == Kind::fragment;
      // Preserve title-bearing command menus and every MenuBar child.
      // An unqualified/frame-qualified standalone Menu with list children
      // is the HTML-style list. Explicit ListMenu is unambiguous in C++.
      const bool listMenu = !menuChild && semanticMenu(n);
      bool menu = !listMenu && (base == "Menu" || base == "MenuItem");
      bool leaf = base == "Button" || base == "Label" || base == "CheckBox" || base == "RadioButton"
        || base == "Switch" || documentFactory(name,"Summary") || documentText(name) || documentFactory(name, "Option");
      // A qualified custom component (e.g. sample::ColorPicker) still takes props.
      bool selection = (base == "Select" || base == "FileInput" || base == "ColorPicker" || base == "DatePicker")
        && (name == base || name.starts_with("ladybyte::ui::declarative::")
          || name.starts_with(api));
      const bool semantic = listMenu || semanticContainer(name, base);
      const bool metadata = metadataElement(name) || choiceMetadata(name) || documentFactory(name,"Source");
      bool builtin = metadata || semantic || documentVoid(name) || fragment || menu || leaf || base == "Panel" || base == "FocusScope"
        || base == "Portal" || base == "Popup" || base == "Popover" || base == "Dialog" || base == "Tooltip"
        || base == "TooltipContent" || base == "Toolbar" || base == "MenuBar" || base == "Separator"
        || base == "TextInput" || base == "TextArea" || base == "ScrollBar" || base == "Image" || documentFactory(name,"Picture")
        || base == "Canvas" || base == "Slider" || base == "SpinBox" || base == "ComboBox"
        || selection || base == "ProgressBar" || documentFactory(name, "Meter");
      // A nested factory can return an unstyled description. Mark its root
      // so selectors in the caller cannot reach the factory's internals.
      bool boundary = inScope && !builtin && !std::ranges::any_of(n.children, [&](const auto& child) {
        return scopedStyleChild(n, child);
      });
      if (boundary) {
        write(api);
        write("withStyles(");
      }
      std::vector<const Node*> props, methods, children;
      const Node* title = nullptr;
      for (auto& item : n.children) {
        if (item.kind == Kind::comment || scopedStyleChild(n, item)) {
          continue;
        }
        if (item.kind != Kind::attribute) {
          children.push_back(&item);
          continue;
        }
        auto& key = item.value;
        if (menu && key == (base == "Menu" ? "title" : "label")) {
          title = &item;
        } else if (key != "props" && (builtin || methodAttribute(Profile::ladybyte, key))) {
          methods.push_back(&item);
        } else {
          props.push_back(&item);
        }
      }
      const bool rich = richTextRoot(name) && std::ranges::any_of(children, [](const auto* child) {
        return child->inlineMarkup;
      });
      // Builder setters return rvalue references. Materialize the final value
      // before it can escape into a reference or decltype(auto) return.
      if (!methods.empty() || rich) {
        write("auto(");
      }
      if (base == "Separator" && !menuChild) {
        write(api);
        write("Element<::ladybyte::ui::Separator>");
      } else if (listMenu) {
        write(api);
        write("ListMenu");
      } else if (fragment) {
        write(api);
        write("Fragment");
      } else {
        component(n);
      }
      write("(");
      bool comma = false;
      auto separator = [&] {
        if (comma) {
          write(", ");
        }
        comma = true;
      };
      if (title) {
        separator();
        emit(*title);
      }
      properties(n, props, comma);
      if (rich) {
        // Rich text uses a single description and its inline text tree,
        // never a list of child widget descriptions.
      } else if ((leaf || (metadata && (base == "Title" || base == "Style"))) && children.size() > 1) {
        separator();
        write("::std::string{}");
        for (auto child : children) {
          write(" + ::std::string(");
          emit(*child);
          write(")");
        }
      } else {
        for (auto child : children) {
          separator();
          bool label = child->kind == Kind::text
            && (semantic || fragment || base == "Panel" || base == "FocusScope" || base == "Toolbar");
          if (label) {
            write(api);
            write("Label(");
          }
          emit(*child, !listMenu && (base == "Menu" || base == "MenuBar"));
          if (label) {
            write(")");
          }
        }
      }
      write(")");
      if (rich) {
        write(".richText(::ladybyte::core::RichText::join(");
        bool first = true;
        for (auto child : children) {
          if (!first) write(", ");
          first = false;
          richChild(*child);
        }
        write("))");
      }
      for (auto attr : methods) {
        locate(attr->range.begin.line);
        auto method = attr->value;
        if (method == "for" && documentFactory(name, "Label")) method = "labelFor";
        if ((method == "colspan" && (documentFactory(name,"Th")||documentFactory(name,"Td"))) ||
            (method == "span" && (documentFactory(name,"Col")||documentFactory(name,"Colgroup")))) method="columnSpan";
        if (method=="scope" && documentFactory(name,"Th")) method="headerScope";
        if (method == "name" && (base == "TextInput" || base == "TextArea" || base == "CheckBox" || base == "RadioButton" || base == "Switch" || base == "Slider" || base == "SpinBox" || base == "Select" || base == "ComboBox")) method = "formName";
        if (method == "class") {
          method = "classes";
        }
        if (method == "bind:text") {
          method = "bindText";
        }
        if (method == "bind:enabled") {
          method = "bindEnabled";
        }
        if (method == "bind:visible") {
          method = "bindVisible";
        }
        if (method == "bind:checked") {
          method = "bindChecked";
        }
        if (method == "bind:open") {
          method = "bindOpen";
        }
        if (method == "bind:value") {
          method = "bindValue";
        }
        if (method == "bind:selectedIndex") {
          method = "bindSelectedIndex";
        }
        if (method.starts_with("on:")) {
          method = "template on<" + method.substr(3) + ">";
        }
        write(".");
        attribute(*attr, method);
        write("(");
        if (method == "columnSpan" && (attr->value == "span" || attr->value == "colspan") && attr->children.front().kind == Kind::string) {
          int span=0; for (char c:attr->children.front().value) span=span*10+c-'0';
          write(std::to_string(span));
        } else if (method != "expand" || attr->children.front().kind != Kind::boolean) {
          emit(*attr);
        }
        write(")");
      }
      if (!methods.empty() || rich) {
        write(")");
      }
      if (boundary) {
        write(", {}, {})");
      }
    }
  }  // namespace detail
}  // namespace lbx
