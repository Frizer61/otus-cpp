import math
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory


def write_matrix(path, rows):
    path.write_text("".join(" ".join(map(str, row)) + "\n" for row in rows))


def csv_row(label, first_pixel, last_pixel=0):
    pixels = [0] * 784
    pixels[41] = first_pixel
    pixels[-1] = last_pixel
    return ",".join(map(str, [label, *pixels]))


def run(binary, *args):
    return subprocess.run([str(binary), *map(str, args)], capture_output=True, text=True)


def main(binary):
    with TemporaryDirectory(prefix="fashion mnist ") as temp_dir:
        root = Path(temp_dir)
        w1 = root / "w1.txt"
        w2 = root / "w2.txt"
        model = root / "model.txt"
        test = root / "test.csv"

        first_layer = [[0] * 128 for _ in range(784)]
        first_layer[41][5] = 4
        first_layer[783][5] = -4
        second_layer = [[0] * 10 for _ in range(128)]
        second_layer[5][3] = 1
        second_layer[11][7] = 1.5
        write_matrix(w1, first_layer)
        write_matrix(w2, second_layer)
        model.write_text(w1.read_text() + w2.read_text())

        # A dim pixel keeps class 7 ahead only with input normalization.
        # The last row uses a different label to check the accuracy calculation.
        test.write_bytes("\r\n".join([
            csv_row(7, 32), csv_row(3, 255), csv_row(7, 255, 255), csv_row(9, 32)
        ]).encode())
        for weights in (model, w1):
            result = run(binary, test, weights)
            assert result.returncode == 0 and not result.stderr, result
            assert math.isclose(float(result.stdout), 0.75), result

        valid_row = csv_row(3, 255)
        for invalid_csv in ("", "3,255", valid_row + ",0", csv_row(3, 256), csv_row(10, 255)):
            test.write_text(invalid_csv)
            result = run(binary, test, model)
            assert result.returncode == 1 and not result.stdout and result.stderr, result

        test.write_text(valid_row)
        w2.unlink()
        result = run(binary, test, w1)
        assert result.returncode == 1 and not result.stdout and "w2.txt" in result.stderr, result
        model.write_text(w1.read_text() + "0\n")
        result = run(binary, test, model)
        assert result.returncode == 1 and not result.stdout and result.stderr, result


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
