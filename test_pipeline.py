import math
import pathlib
import statistics
import subprocess
import sys
import unittest


BIN = pathlib.Path(sys.argv.pop(1)).resolve()
DATASET = pathlib.Path(sys.argv.pop(1)).resolve()


def run(program, data):
    return subprocess.run([str(BIN / program)], input=data, capture_output=True, timeout=30)


def row(price):
    return f'1,"room, with commas",2,host,Manhattan,Midtown,40,-73,Private room,{price},1,0,,,1,365\n'.encode()


class PipelineTests(unittest.TestCase):
    def calculate(self, kind, chunks):
        mapped = []
        for chunk in chunks:
            part = run("mapper_" + kind, chunk)
            self.assertEqual(part.returncode, 0, part.stderr)
            self.assertEqual(part.stderr, b"")
            mapped.extend(part.stdout.splitlines(keepends=True))
        reduced = run("reducer_" + kind, b"".join(sorted(mapped)))
        self.assertEqual(reduced.returncode, 0, reduced.stderr)
        self.assertEqual(reduced.stderr, b"")
        return float(reduced.stdout)

    def test_unequal_partitions(self):
        chunks = [row(10), b"", row(20) + row(30) + row(40)]
        self.assertEqual(self.calculate("mean", chunks), 25)
        self.assertEqual(self.calculate("variance", chunks), 125)

    def test_single_price(self):
        self.assertEqual(self.calculate("mean", [row(7)]), 7)
        self.assertEqual(self.calculate("variance", [row(7)]), 0)

    def test_dataset(self):
        raw = DATASET.read_bytes()
        lines = raw.splitlines(keepends=True)
        prices = [int(line.split(b",")[-7]) for line in lines]
        self.assertEqual(len(prices), 48895)
        self.assertEqual(sum(prices), 7467278)
        expected = {"mean": statistics.mean(prices), "variance": statistics.pvariance(prices)}
        chunks = [b"", b"".join(lines[:1]), b"".join(lines[1:18]),
                  b"".join(lines[18:2048]), b"".join(lines[2048:])]
        for kind in ["mean", "variance"]:
            for parts in [[raw], chunks, list(reversed(chunks))]:
                with self.subTest(kind=kind, chunks=len(parts)):
                    actual = self.calculate(kind, parts)
                    self.assertTrue(math.isclose(actual, expected[kind], rel_tol=1e-11),
                                    (actual, expected[kind]))

    def test_empty_and_invalid_input(self):
        for kind in ["mean", "variance"]:
            empty = run("mapper_" + kind, b"")
            self.assertEqual(empty.returncode, 0)
            self.assertEqual(empty.stdout, b"")
            for program, data in [("reducer_" + kind, b""),
                                  ("mapper_" + kind, row("bad")),
                                  ("reducer_" + kind, b"broken record\n")]:
                result = run(program, data)
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(result.stdout, b"")
                self.assertTrue(result.stderr)


if __name__ == "__main__":
    unittest.main()
