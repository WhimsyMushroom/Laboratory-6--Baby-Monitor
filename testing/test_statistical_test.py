import unittest
from statistical_test import binomial_upper_tail, evaluate, wilson_interval


class StatisticalTestTests(unittest.TestCase):
    def test_edge_counts(self):
        result = evaluate([[138, 0, 4], [1, 107, 6]])
        self.assertEqual(result["total"], 256)
        self.assertEqual(result["correct"], 245)
        self.assertAlmostEqual(result["accuracy"], 245 / 256)
        self.assertAlmostEqual(result["classes"][0]["precision"], 138 / 139)
        self.assertAlmostEqual(result["classes"][0]["recall"], 138 / 142)
        self.assertAlmostEqual(result["classes"][1]["f1"], 214 / 221)

    def test_wilson_bounds(self):
        low, high = wilson_interval(5, 10)
        self.assertAlmostEqual(low, 0.2366, places=4)
        self.assertAlmostEqual(high, 0.7634, places=4)
        self.assertIsNone(wilson_interval(0, 0))

    def test_exact_binomial(self):
        self.assertAlmostEqual(binomial_upper_tail(3, 3), 0.125)
        self.assertAlmostEqual(binomial_upper_tail(2, 3), 0.5)
        self.assertEqual(binomial_upper_tail(0, 3), 1)

    def test_uncertain_is_an_error(self):
        result = evaluate([[0, 0, 2], [0, 1, 0]])
        self.assertEqual(result["correct"], 1)
        self.assertIsNone(result["classes"][0]["precision"])

    def test_invalid_counts(self):
        for counts in ([[0, 0, 0], [0, 0, 0]], [[-1, 0, 0], [0, 1, 0]], [[1, 0], [0, 1]]):
            with self.assertRaises(ValueError):
                evaluate(counts)


if __name__ == "__main__":
    unittest.main()
