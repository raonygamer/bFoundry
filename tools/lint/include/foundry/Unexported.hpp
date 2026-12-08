#pragma once

// A public header's declarations, for tools/lint/Violations.cpp: its path holds
// include/foundry/, as the runtime's public headers' do.
namespace foundry::lint
{
    void unexported(); // expect: custom-missing-export

    struct Unexported // expect: custom-missing-export
    {
        void defined();
    };
}
