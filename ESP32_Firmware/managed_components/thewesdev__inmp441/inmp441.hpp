#ifndef COMPONENT_INMP441_HPP
#define COMPONENT_INMP441_HPP

#include "inmp441.h"

namespace inmp441 {
	inline esp_err_t init(void) { return inmp441_init(); }

	inline esp_err_t stop(void) { return inmp441_stop(); }

	inline esp_err_t read_samples(int32_t *buffer) {
		return inmp441_read_samples(buffer);
	}
} // namespace inmp441

#endif
