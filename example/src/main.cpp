#include "test/graphics_tests.h"
#include "test/app_tests.h"
#include "test/ui_tests.h"
#include "test/util_tests.h"

#include "demo/run_demos.h"

void run_tests() {
    // graphics_tests.h
    {
        // test_uniform();
        // test_cube();
        // test_texture();
        // test_skybox();
        // test_render_target();
        // test_separate_invocations();
        // test_same_invocation_twice();
        // test_sampler_array();
    }

    // app_tests.h
    {
        // test_application();
    }
    
    // ui_tests.h
    {
        // test_ui_renderer();
        // test_load_font();
        test_ui_context();
    }

    // util_tests.h
    {
        // test_signal();
        // test_link();
    }
}

int main(int argc, char** argv) {

    // run_tests();

    run_demos();

    return 0;
}