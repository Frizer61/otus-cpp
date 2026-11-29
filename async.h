#pragma once

#include <cstddef>

namespace async {

using handle_t = void*;

handle_t connect(std::size_t bulk);
// Общий контекст принимает статические команды и живёт дольше дочернего.
handle_t connect(std::size_t bulk, handle_t shared);
void receive(handle_t handle, const char* data, std::size_t size);
// Выводит накопленные статические команды, сохраняя контекст.
void flush(handle_t handle);
void disconnect(handle_t handle);

}
