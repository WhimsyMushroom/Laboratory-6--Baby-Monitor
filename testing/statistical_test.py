"""Evaluate a two-class Edge Impulse confusion matrix using only Python's standard library."""
import argparse
import json
import math
from pathlib import Path
from statistics import NormalDist


def wilson_interval(successes, total, confidence=0.95):
    if total == 0:
        return None
    z = NormalDist().inv_cdf((1 + confidence) / 2)
    p = successes / total
    denominator = 1 + z * z / total
    center = (p + z * z / (2 * total)) / denominator
    radius = z * math.sqrt(p * (1 - p) / total + z * z / (4 * total**2)) / denominator
    return max(0.0, center - radius), min(1.0, center + radius)


def binomial_upper_tail(successes, total):
    """One-sided exact P(X >= successes) for X ~ Binomial(total, 0.5)."""
    if successes == 0:
        return 1.0
    logs = [
        math.lgamma(total + 1) - math.lgamma(k + 1) - math.lgamma(total - k + 1)
        - total * math.log(2)
        for k in range(successes, total + 1)
    ]
    peak = max(logs)
    return min(1.0, math.exp(peak) * sum(math.exp(v - peak) for v in logs))


def evaluate(counts):
    if (not isinstance(counts, list) or len(counts) != 2
            or any(not isinstance(row, list) or len(row) != 3 for row in counts)
            or any(type(n) is not int or n < 0 for row in counts for n in row)):
        raise ValueError("counts must be two rows of three non-negative integers")
    total = sum(map(sum, counts))
    if not total:
        raise ValueError("the matrix must contain at least one outcome")
    correct = counts[0][0] + counts[1][1]
    classes = []
    for i in range(2):
        tp = counts[i][i]
        actual = sum(counts[i])
        predicted = counts[0][i] + counts[1][i]
        precision = tp / predicted if predicted else None
        recall = tp / actual if actual else None
        f1 = 2 * tp / (actual + predicted) if actual + predicted else None
        classes.append({"support": actual, "precision": precision, "recall": recall,
                        "f1": f1, "recall_ci": wilson_interval(tp, actual)})
    recalls = [c["recall"] for c in classes]
    return {"total": total, "correct": correct, "accuracy": correct / total,
            "accuracy_ci": wilson_interval(correct, total), "classes": classes,
            "balanced_accuracy": sum(recalls) / 2 if None not in recalls else None,
            "p_value": binomial_upper_tail(correct, total)}


def percent(value):
    return "N/A" if value is None else f"{100 * value:.2f}%"


def interval_text(interval):
    return "N/A" if interval is None else f"{percent(interval[0])}–{percent(interval[1])}"


def make_report(data):
    if data.get("labels") != ["crying", "noise"] or data.get("columns") != ["crying", "noise", "uncertain"]:
        raise ValueError("expected crying/noise rows and crying/noise/uncertain columns")
    result = evaluate(data["counts"])
    lines = [
        "Baby Monitor statistical test",
        f"Source: {data.get('source', 'unspecified')}",
        f"Reference: {data.get('url', 'unspecified')}",
        f"Outcomes: {result['total']}",
        f"Accuracy: {percent(result['accuracy'])} ({result['correct']}/{result['total']})",
        f"Accuracy 95% Wilson CI: {interval_text(result['accuracy_ci'])}",
        f"Balanced accuracy: {percent(result['balanced_accuracy'])}",
    ]
    for label, metrics in zip(data["labels"], result["classes"]):
        lines += [
            f"{label}: support={metrics['support']}, precision={percent(metrics['precision'])}, "
            f"recall={percent(metrics['recall'])}, F1={percent(metrics['f1'])}",
            f"  Recall 95% Wilson CI: {interval_text(metrics['recall_ci'])}",
        ]
    lines += [
        f"One-sided exact binomial p (H0: accuracy = 0.5): {result['p_value']:.6g}",
        "Uncertain outcomes count as errors. Intervals and p assume independent outcomes.",
        "Related windows can make uncertainty look too small. Evaluate independent recordings",
        "to assess real-world performance. Studio results may differ from the flashed model.",
    ]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--matrix", type=Path, default=Path(__file__).with_name("edge_matrix.json"))
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = make_report(json.loads(args.matrix.read_text(encoding="utf-8")))
    print(report, end="")
    if args.output:
        args.output.write_text(report, encoding="utf-8")


if __name__ == "__main__":
    main()
