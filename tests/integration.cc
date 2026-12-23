#include <catch2/catch_test_macros.hpp>

#include "view.lbxh"

TEST_CASE("Generated bindings, callbacks, references and keyed identity use the retained UI") {
  using namespace ladybyte;
  ui::Context context;
  sample::View view;

  struct Host {
      sample::View* view;

      auto render() {
        return view->render();
      }
  };

  ui::declarative::mount<Host>(context, &view);
  REQUIRE(view.label.get());
  CHECK(view.label.get()->text() == "Counter: 0");
  auto* first = view.buttons[0].get();
  REQUIRE(first);
  REQUIRE(first->requestFocus());
  CHECK(first->text() == "0");
  first->clicked.publish(ui::Clicked{});
  context.update();
  CHECK(view.label.get()->text() == "Counter: 1");
  CHECK(view.renders == 1);
  view.reverse.set(true);
  context.update();
  CHECK(view.renders == 2);
  CHECK(view.buttons[0].get() == first);
  CHECK(first->isFocused());
  first->clicked.publish(ui::Clicked{});
  context.update();
  CHECK(view.label.get()->text() == "Counter: 2");
  ui::declarative::unmount(context);
  CHECK_FALSE(view.label.get());
  CHECK_FALSE(view.buttons[0].get());
  ui::declarative::setContent(context, sample::Badge());
}

TEST_CASE("Typed event, numeric binding and component children share native UI state") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  context.setStyleSheet(".first {padding: 3px} .second {height: 20px}");
  ElementRef<ui::Label> ref;
  State<int> value{12};
  setContent(context, sample::Meter(ref, value));
  auto* label = ref.get();
  REQUIRE(label);
  CHECK(label->text() == "12");
  CHECK(label->style().padding.left == 3);
  CHECK(label->style().height == 20);
  label->events.publish(sample::Changed{});
  context.update();
  REQUIRE(ref.get() == label);
  CHECK(label->text() == "42");
}

TEST_CASE("LBX controls update through native events and distinguish both separators") {
  using namespace ladybyte;
  ui::Context context;
  ui::declarative::State<double> volume{25};
  ui::declarative::ElementRef<ui::Slider> slider;
  ui::declarative::ElementRef<ui::ProgressBar> progress;
  ui::declarative::setContent(context, sample::Controls(volume, slider, progress));
  context.resize({300, 500});
  context.layout();
  REQUIRE(slider.get());
  REQUIRE(progress.get());
  auto bounds = slider.get()->bounds();
  auto point = ui::Vec2{bounds.width / 2, bounds.y + bounds.height / 2};
  context.dispatchEvent(ui::Input{ui::Action::Down, point});
  context.dispatchEvent(ui::Input{ui::Action::Up, point});
  context.update();
  CHECK(volume.get() == 50);
  CHECK(progress.get()->value() == 50);
}

TEST_CASE("LBX mounts autofocus after handlers and retains the current child") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  ElementRef<ui::Button> ref;
  int gains = 0;
  setContent(context, sample::FocusView(ref, gains));
  REQUIRE(ref.get());
  CHECK(gains == 1);
  CHECK(ref.get()->isFocused());
  REQUIRE(context.focusManager().focusNext());
  auto* cancel = context.focusManager().focused();
  REQUIRE(cancel != ref.get());
  setContent(context, sample::FocusView(ref, gains));
  CHECK(context.focusManager().focused() == cancel);
  REQUIRE(ref.get()->requestFocus());
  CHECK(gains == 2);
  setContent(context, Panel());
  CHECK_FALSE(ref.get());
  CHECK_FALSE(context.focusManager().focused());
}

TEST_CASE("LBX Canvas clips local drawing and captures movement beyond bounds") {
  using namespace ladybyte;
  ui::Context context;
  context.resize({80, 60});
  ui::declarative::ElementRef<ui::Canvas> ref;
  int moves = 0;
  ui::declarative::setContent(context, sample::Drawing(ref, moves));
  graphics::DisplayList list;
  graphics::Canvas recorder(list);
  context.paint(recorder);
  REQUIRE(ref.get());
  auto& node = *ref.get();
  CHECK(node.localToGlobal({2, 1}) == ui::Vec2{6, 5});
  CHECK(node.globalToLocal({6, 5}) == ui::Vec2{2, 1});
  auto commands = list.commands();
  REQUIRE(commands.size() >= 5);
  auto local = commands.last(5);
  CHECK(std::holds_alternative<graphics::Save>(local[0]));
  CHECK(std::get<graphics::ClipRect>(local[1]).rect.width == 72);
  CHECK(std::get<graphics::Translate>(local[2]).offset == ui::Vec2{4, 4});
  CHECK(std::get<graphics::DrawEllipse>(local[3]).rect.x == 31);
  CHECK(std::holds_alternative<graphics::Restore>(local[4]));
  context.dispatchEvent(ui::Input{ui::Action::Down, {6, 5}});
  CHECK(node.isFocused());
  CHECK(node.hasPointerCapture());
  context.dispatchEvent(ui::Input{ui::Action::Move, {90, 90}});
  CHECK(moves == 1);
  node.releasePointer();
  context.dispatchEvent(ui::Input{ui::Action::Move, {92, 92}});
  CHECK(moves == 1);
  ui::declarative::unmount(context);
  CHECK_FALSE(ref.get());
}

TEST_CASE("LBX Image retains a cropped high density frame beyond unmount") {
  using namespace ladybyte;
  ui::Context context;
  context.resize({10, 10});
  auto image = std::make_shared<const graphics::ImageData>(
    core::Size<int>{8, 4}, std::vector<std::uint32_t>(32), 2);
  std::weak_ptr<const graphics::ImageData> weak = image;
  ui::declarative::setContent(context, sample::Thumbnail(image));
  graphics::DisplayList list;
  graphics::Canvas recorder(list);
  context.paint(recorder);
  image.reset();
  ui::declarative::unmount(context);
  REQUIRE_FALSE(weak.expired());
  REQUIRE(list.commands().size() >= 2);
  auto& draw = std::get<graphics::DrawImage>(list.commands().last(2).front());
  CHECK(draw.destination.x == -10);
  CHECK(draw.destination.width == 20);
  CHECK(draw.opacity == 0.5f);
  list.clear();
  CHECK(weak.expired());
}

TEST_CASE("LBX editors share committed state without publishing preedit") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  context.resize({240, 160});
  State<std::string> value{"one"};
  ElementRef<ui::TextInput> field;
  ElementRef<ui::TextArea> area;
  setContent(context, sample::EditorFields(value, field, area));
  REQUIRE(field.get()->requestFocus());
  ui::Input input{ui::Action::Composition};
  input.text = "文";
  CHECK(context.dispatchEvent(input));
  CHECK(value.get() == "one");
  input.action = ui::Action::Text;
  CHECK(context.dispatchEvent(input));
  context.update();
  CHECK(value.get() == "one文");
  CHECK(area.get()->value() == "one文");
  value.set("two");
  context.update();
  CHECK(field.get()->value() == "two");
  CHECK(area.get()->value() == "two");
}

TEST_CASE("Popup bindings receive initial opening and outside and Escape dismissal") {
  using namespace ladybyte;
  ui::Context context;
  context.resize({320, 180});
  ui::declarative::State<bool> open{true};
  ui::declarative::ElementRef<ui::Popup> popup;
  int opened = 0, closed = 0;
  ui::declarative::setContent(context, sample::Options(open, popup, opened, closed));
  context.layout();
  CHECK(opened == 1);
  REQUIRE(popup.get());
  CHECK(popup.get()->bounds().y > 0);
  CHECK(context.dispatchEvent(ui::Input{ui::Action::Down, {300, 160}}));
  CHECK_FALSE(open.get());
  context.update();
  open.set(true);
  context.update();
  CHECK(popup.get()->isOpen());
  CHECK(context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 27}));
  CHECK_FALSE(open.get());
  CHECK(opened == 2);
  CHECK(closed == 2);
}

TEST_CASE("LBX popover restores focus after picking a color") {
  using namespace ladybyte;
  ui::Context c;
  c.resize({240, 180});
  ui::declarative::State<std::string> color{"#000000"};
  ui::declarative::State<bool> open{false};
  ui::declarative::setContent(c, sample::Palette(color, open));
  c.dispatchEvent(ui::Input{ui::Action::Down, {10, 10}});
  c.dispatchEvent(ui::Input{ui::Action::Up, {10, 10}});
  c.update();
  REQUIRE(open.get());
  REQUIRE(c.focusManager().focused());
  CHECK(c.focusManager().focused()->text() == "Coral");
  c.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, 13});
  c.update();
  CHECK(color.get() == "#ee8866");
  CHECK_FALSE(open.get());
  REQUIRE(c.focusManager().focused());
  CHECK(c.focusManager().focused()->text() == "Color");
}

TEST_CASE("LBX selection widgets mount with typed values, bindings and focus") {
  using namespace ladybyte;
  using namespace ui::declarative;
  ui::Context context;
  ElementRef<ui::Select> select;
  ElementRef<ui::ColorPicker> color;
  ElementRef<ui::DatePicker> date;
  State<ui::Color> model{ui::Color{1, 2, 3}};
  setContent(context, choices::Choices(select, color, date, model));
  context.resize({300, 450});
  context.layout();
  REQUIRE(select.get());
  REQUIRE(color.get());
  REQUIRE(date.get());
  CHECK(select.get()->selectedIndex() == 1);
  CHECK(date.get()->value() == std::chrono::year{2024} / 2 / 29);
  CHECK(date.get()->isFocused());
  model.set({255, 0, 0});
  context.update();
  CHECK(color.get()->value() == model.get());
  REQUIRE(color.get()->requestFocus());
  for (unsigned key : {13, 0x4000004a, 13}) {
    context.dispatchEvent(ui::Input{ui::Action::KeyDown, {}, key});
  }
  CHECK(model.get() == ui::Color{});
}

TEST_CASE("LBX navigation reconciles route factories and updates active link styles") {
  using namespace ladybyte::ui;
  Context context;
  context.setStyleSheet(".active-route { color: #112233 }");
  auto n = sample::screens();
  declarative::ElementRef<Button> link;
  int completed = 0;
  declarative::setContent(context, sample::navigationView(n, link, completed));
  REQUIRE(link.get());
  REQUIRE(link.get()->requestFocus());
  REQUIRE(context.dispatchEvent(Input{Action::KeyDown, {}, 13}));
  context.update();
  REQUIRE(n->current());
  CHECK(n->current()->route.path.at("id") == "42");
  CHECK(link.get()->style().foreground.red == 17);
  REQUIRE(context.focusManager().focused());
  CHECK(context.focusManager().focused()->text() == "42");
  auto* page = context.focusManager().focused();
  declarative::setContent(context, sample::navigationView(n, link, completed));
  CHECK(context.focusManager().focused() == page);
  REQUIRE(n->push("/"));
  context.update();
  CHECK(link.get()->style().foreground.red != 17);
  CHECK(completed == 2);
}
