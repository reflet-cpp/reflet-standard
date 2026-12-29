#include <reflet_tests/benchmark/bench_registry.h>

#include <reflet_kits/standard/charts/graph_line.h>
#include <reflet_kits/standard/charts/heat_map.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_kits/standard/controls/slider.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/input/events.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

namespace reflet::bench {

  namespace {

    struct RetainedDashboardTree {
      Frame root;
      Frame sidebar;
      Frame topbar;
      Frame main_area;
      Frame inspector;

      std::array<Button, 8> sidebar_buttons;
      std::array<Slider, 2> sidebar_sliders;

      std::array<Button, 4> topbar_buttons;
      std::array<Frame, 2> topbar_indicators;

      std::array<Frame, 4> metric_cards;
      std::array<DefaultGraphLine, 4> card_graphs;
      std::array<Button, 4> card_buttons;
      std::array<Slider, 8> card_sliders;
      HeatMap<32, 32> main_heatmap;
      std::array<Button, 6> main_buttons;

      std::array<Slider, 8> inspector_sliders;
      std::array<Button, 4> inspector_buttons;
      std::array<Frame, 2> inspector_panels;

      void initialize(const Font& font) {
        root.bounds(0.0f, 0.0f, 1920.0f, 1080.0f);

        sidebar.bounds(20.0f, 20.0f, 260.0f, 1040.0f);
        root.addChild(&sidebar);
        for (std::size_t i = 0; i < sidebar_buttons.size(); ++i) {
          sidebar_buttons[i].bounds(40.0f, 100.0f + static_cast<float>(i) * 55.0f, 220.0f, 44.0f);
          sidebar_buttons[i].font(font);
          sidebar.addChild(&sidebar_buttons[i]);
        }
        for (std::size_t i = 0; i < sidebar_sliders.size(); ++i) {
          sidebar_sliders[i].bounds(40.0f, 560.0f + static_cast<float>(i) * 60.0f, 220.0f, 24.0f);
          sidebar.addChild(&sidebar_sliders[i]);
        }

        topbar.bounds(300.0f, 20.0f, 1600.0f, 70.0f);
        root.addChild(&topbar);
        for (std::size_t i = 0; i < topbar_buttons.size(); ++i) {
          topbar_buttons[i].bounds(1100.0f + static_cast<float>(i) * 120.0f, 32.0f, 110.0f, 46.0f);
          topbar_buttons[i].font(font);
          topbar.addChild(&topbar_buttons[i]);
        }
        for (std::size_t i = 0; i < topbar_indicators.size(); ++i) {
          topbar_indicators[i].bounds(900.0f + static_cast<float>(i) * 90.0f, 32.0f, 80.0f, 46.0f);
          topbar.addChild(&topbar_indicators[i]);
        }

        main_area.bounds(300.0f, 110.0f, 1200.0f, 950.0f);
        root.addChild(&main_area);
        for (std::size_t i = 0; i < metric_cards.size(); ++i) {
          metric_cards[i].bounds(310.0f + static_cast<float>(i % 2) * 440.0f,
                                 120.0f + static_cast<float>(i / 2) * 200.0f, 420.0f, 180.0f);
          card_graphs[i].bounds(320.0f + static_cast<float>(i % 2) * 440.0f,
                                190.0f + static_cast<float>(i / 2) * 200.0f, 400.0f, 60.0f);
          card_buttons[i].bounds(320.0f + static_cast<float>(i % 2) * 440.0f,
                                 260.0f + static_cast<float>(i / 2) * 200.0f, 90.0f, 30.0f);
          card_buttons[i].font(font);
          card_sliders[i * 2].bounds(420.0f + static_cast<float>(i % 2) * 440.0f,
                                     260.0f + static_cast<float>(i / 2) * 200.0f, 140.0f, 20.0f);
          card_sliders[i * 2 + 1].bounds(570.0f + static_cast<float>(i % 2) * 440.0f,
                                         260.0f + static_cast<float>(i / 2) * 200.0f, 140.0f, 20.0f);
          metric_cards[i].addChild(&card_graphs[i]);
          metric_cards[i].addChild(&card_buttons[i]);
          metric_cards[i].addChild(&card_sliders[i * 2]);
          metric_cards[i].addChild(&card_sliders[i * 2 + 1]);
          main_area.addChild(&metric_cards[i]);
        }

        main_heatmap.bounds(310.0f, 540.0f, 880.0f, 320.0f);
        main_heatmap.setDimensions(16, 16);
        main_area.addChild(&main_heatmap);

        for (std::size_t i = 0; i < main_buttons.size(); ++i) {
          main_buttons[i].bounds(310.0f + static_cast<float>(i) * 140.0f, 880.0f, 130.0f, 40.0f);
          main_buttons[i].font(font);
          main_area.addChild(&main_buttons[i]);
        }

        inspector.bounds(1520.0f, 110.0f, 380.0f, 950.0f);
        root.addChild(&inspector);
        for (std::size_t i = 0; i < inspector_sliders.size(); ++i) {
          inspector_sliders[i].bounds(1540.0f, 130.0f + static_cast<float>(i) * 50.0f, 340.0f, 24.0f);
          inspector.addChild(&inspector_sliders[i]);
        }
        for (std::size_t i = 0; i < inspector_buttons.size(); ++i) {
          inspector_buttons[i].bounds(1540.0f, 550.0f + static_cast<float>(i) * 60.0f, 340.0f, 44.0f);
          inspector_buttons[i].font(font);
          inspector.addChild(&inspector_buttons[i]);
        }
        for (std::size_t i = 0; i < inspector_panels.size(); ++i) {
          inspector_panels[i].bounds(1540.0f, 810.0f + static_cast<float>(i) * 110.0f, 340.0f, 90.0f);
          inspector.addChild(&inspector_panels[i]);
        }
      }
    };

  }  // namespace

  void runStandardPipelineBenchmarks(PipelineContext& ctx, std::vector<BenchmarkResult>& results) {
    const int num_iterations = ctx.num_iterations;
    const int num_warmup = ctx.num_warmup;
    const int total_runs = num_warmup + num_iterations;

    std::printf("[4s] Running Standard Widget Tree Hit-Test & Dispatch (68 widgets, 1,000 events)...\n");

    RetainedDashboardTree dashboard;
    dashboard.initialize(ctx.font_reg);

    std::vector<MouseEvent> test_events;
    test_events.reserve(1000);
    for (int i = 0; i < 1000; ++i) {
      MouseEvent ev{};
      ev.position = Point(static_cast<float>((i * 37) % 1920), static_cast<float>((i * 29) % 1080));
      switch (i % 4) {
        case 0:
          ev.type = MouseEventType::Down;
          ev.button = 1;
          break;
        case 1:
          ev.type = MouseEventType::Move;
          ev.button = 1;
          break;
        case 2:
          ev.type = MouseEventType::Up;
          ev.button = 1;
          break;
        default:
          ev.type = MouseEventType::Move;
          ev.button = 0;
          break;
      }
      test_events.push_back(ev);
    }

    BenchmarkResult res{
        .id = "4s",
        .name = "Standard Widget Tree Hit-Test & Dispatch (68w, 1k)",
        .memory_footprint_bytes = sizeof(RetainedDashboardTree),
        .items_per_iteration = 1000.0,
        .is_fps = false,
    };
    res.timings_us.reserve(static_cast<std::size_t>(num_iterations));
    resetHeapCounters();

    for (int run = 0; run < total_runs; ++run) {
      const bool is_timed = (run >= num_warmup);
      if (is_timed) {
        startHeapTracking();
      }

      const auto t0 = Clock::now();

      for (const auto& ev : test_events) {
        MouseEvent event = ev;
        dashboard.root.dispatchMouseEvent(event);
        const bool consumes = dashboard.root.consumesTouchAt(event.position);
        Frame* hit = dashboard.root.frameAtPoint(event.position);
        (void)consumes;
        (void)hit;
      }

      const auto t1 = Clock::now();

      if (is_timed) {
        stopHeapTracking();
        res.timings_us.push_back(toUs(t1 - t0));
      }
    }

    res.total_heap_allocations = heapAllocCount();
    res.total_heap_bytes = heapAllocBytes();
    results.push_back(std::move(res));
  }

}  // namespace reflet::bench

REFLET_REGISTER_PIPELINE_BENCH(kRegStandardWidgetsBench,
                               "kit.standard.widgets",
                               "standard",
                               200,
                               reflet::bench::runStandardPipelineBenchmarks);
