"""rtl生成器脚本与依赖扫描脚本测试"""

import importlib.util
import subprocess
import sys
from pathlib import Path
from types import ModuleType
from typing import Any, cast

import numpy as np
import pytest
from verilator_utils_rtl.common import basic_config

PROJECT_ROOT = Path(__file__).parents[2]


def load_script(name: str) -> ModuleType:
    """按文件路径加载rtl目录下的生成器脚本"""
    path = PROJECT_ROOT / "rtl" / f"{name}.py"
    spec = importlib.util.spec_from_file_location(f"vut_{name}", path)
    assert spec is not None and spec.loader is not None
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def make_env(module: ModuleType) -> Any:
    """创建脚本中定义的仿真环境对象"""
    return cast(Any, module).sim_env()


@pytest.fixture(scope="module")
def cic_filter() -> ModuleType:
    return load_script("cic_filter")


@pytest.fixture(scope="module")
def fir_filter() -> ModuleType:
    return load_script("fir_filter")


class TestCicFilterScript:
    def test_eval_shapes_and_quantization(self, cic_filter: ModuleType) -> None:
        env = make_env(cic_filter)
        env.eval()
        n = round(env.fs / env.f_signal * env.cycle)
        assert env.t.shape == (n,)
        assert env.x.shape == (n,)
        assert env.kernel.ndim == 1
        assert env.kernel.size == 1 + env.n * (env.rate - 1)
        assert env.y.shape == env.t_d.shape
        assert env.q_x.dtype == np.int16
        assert env.q_y.dtype == np.int16
        # 量化结果应当落在16位有符号范围内
        assert np.min(env.q_x) >= -(2**15)
        assert np.max(env.q_x) <= 2**15 - 1
        assert np.min(env.q_y) >= -(2**15)
        assert np.max(env.q_y) <= 2**15 - 1

    def test_eval_affine_quantization(self, cic_filter: ModuleType) -> None:
        env = make_env(cic_filter)
        env.eval(sym_quant=False)
        assert env.q_x.dtype == np.int16
        assert np.all(env.q_x >= -(2**15))
        assert np.all(env.q_x <= 2**15 - 1)

    def test_save(self, cic_filter: ModuleType, tmp_path: Path) -> None:
        env = make_env(cic_filter)
        env.eval()
        env.save(tmp_path)
        with np.load(tmp_path / "cic_filter.npz") as data:
            np.testing.assert_array_equal(data["x"], env.q_x)
            np.testing.assert_array_equal(data["y"], env.q_y)

    def test_sv(self, cic_filter: ModuleType, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
        monkeypatch.setattr(basic_config, "format", False)
        env = make_env(cic_filter)
        env.sv(tmp_path)
        text = (tmp_path / "cic_filter_param.sv").read_text()
        assert "package cic_filter_param;" in text
        assert f"parameter int default_width = {env.width};" in text
        assert f"parameter int default_rate = {env.rate};" in text
        assert f"parameter int default_n = {env.n};" in text

    def test_cli_generates_files(self, tmp_path: Path) -> None:
        """按xmake python规则的方式调用脚本应生成源文件与数据文件，-q时不输出"""
        data_dir = tmp_path / "data"
        source_dir = tmp_path / "source"
        result = subprocess.run(
            [
                sys.executable,
                str(PROJECT_ROOT / "rtl" / "cic_filter.py"),
                "-o",
                str(data_dir),
                "-g",
                str(source_dir),
                "--no-visualize",
                "--no-format",
                "-q",
            ],
            cwd=PROJECT_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )
        assert result.returncode == 0, result.stderr
        assert (source_dir / "cic_filter_param.sv").exists()
        assert (data_dir / "cic_filter.npz").exists()
        assert result.stdout == ""


class TestFirFilterScript:
    def test_eval_shapes_and_quantization(self, fir_filter: ModuleType) -> None:
        env = make_env(fir_filter)
        env.eval()
        n = round(env.fs / env.f_signal * env.cycle)
        assert env.t.shape == (n,)
        assert env.x.shape == (n,)
        assert env.kernel.shape == (env.taps,)
        assert env.shifted_kernel.shape == (env.taps,)
        assert env.y.shape == (n,)
        assert env.shifted_y.shape == (n,)
        assert env.q_x.dtype == np.int16
        assert env.q_kernel.dtype == np.int16
        assert env.q_shifted_kernel.dtype == np.int16
        assert env.q_y.dtype == np.int16
        assert env.q_shifted_y.dtype == np.int16
        assert isinstance(env.is_kernel_sym, bool)
        assert isinstance(env.is_shifted_kernel_sym, bool)

    def test_eval_affine_quantization(self, fir_filter: ModuleType) -> None:
        env = make_env(fir_filter)
        env.eval(sym_quant=False)
        assert env.q_x.dtype == np.int16

    def test_save(self, fir_filter: ModuleType, tmp_path: Path) -> None:
        env = make_env(fir_filter)
        env.eval()
        env.save(tmp_path)
        with np.load(tmp_path / "fir_filter.npz") as data:
            np.testing.assert_array_equal(data["x"], env.q_x)
            np.testing.assert_array_equal(data["y"], env.q_y)
            np.testing.assert_array_equal(data["shifted_y"], env.q_shifted_y)

    def test_sv(self, fir_filter: ModuleType, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
        monkeypatch.setattr(basic_config, "format", False)
        env = make_env(fir_filter)
        env.eval()
        env.sv(tmp_path)
        text = (tmp_path / "fir_filter_param.sv").read_text()
        assert "package fir_filter_param;" in text
        assert f"parameter int data_width = {env.data_width};" in text
        assert f"parameter int weight_width = {env.weight_width};" in text
        assert f"parameter int taps = {env.taps};" in text
        assert f"parameter int parallel = {env.parallel};" in text
        assert f"weights[{env.taps}]" in text
        assert f"shifted_weights[{env.taps}]" in text

    def test_cli_generates_files(self, tmp_path: Path) -> None:
        """按xmake python规则的方式调用脚本应生成源文件与数据文件"""
        data_dir = tmp_path / "data"
        source_dir = tmp_path / "source"
        result = subprocess.run(
            [
                sys.executable,
                str(PROJECT_ROOT / "rtl" / "fir_filter.py"),
                "-o",
                str(data_dir),
                "-g",
                str(source_dir),
                "--no-visualize",
                "--no-format",
                "-q",
            ],
            cwd=PROJECT_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )
        assert result.returncode == 0, result.stderr
        assert (source_dir / "fir_filter_param.sv").exists()
        assert (data_dir / "fir_filter.npz").exists()
        assert result.stdout == ""


class TestScanDeps:
    @staticmethod
    def run_scan(*args: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [sys.executable, str(PROJECT_ROOT / "script" / "scan_deps.py"), *args],
            cwd=PROJECT_ROOT,
            capture_output=True,
            text=True,
            check=False,
        )

    def test_reports_project_dependencies(self) -> None:
        result = self.run_scan("rtl/cic_filter.py")
        assert result.returncode == 0
        lines = result.stdout.removeprefix("Depends:\n").splitlines()
        assert "rtl/cic_filter.py" in lines
        assert "rtl/verilator_utils_rtl/__init__.py" in lines
        assert "rtl/verilator_utils_rtl/common.py" in lines
        # 虚拟环境中的第三方包不应被列为项目依赖
        assert all(".venv" not in line for line in lines)
        # 输出必须稳定，否则xmake会因依赖文件顺序变化而反复重建
        assert lines == sorted(lines)

    def test_output_file(self, tmp_path: Path) -> None:
        output_path = tmp_path / "deps" / "deps.txt"
        result = self.run_scan("-o", str(output_path), "rtl/fir_filter.py")
        assert result.returncode == 0
        assert output_path.exists()
        lines = output_path.read_text().splitlines()
        assert "rtl/fir_filter.py" in lines
        assert "rtl/verilator_utils_rtl/dsp.py" in lines

    def test_absolute_script_path(self) -> None:
        result = self.run_scan(str(PROJECT_ROOT / "rtl" / "cic_filter.py"))
        assert result.returncode == 0
        assert "rtl/cic_filter.py" in result.stdout.removeprefix("Depends:\n").splitlines()

    @pytest.mark.parametrize("script", ["rtl/not_exists.py", "rtl/cic_filter.sv"])
    def test_rejects_non_python_script(self, script: str) -> None:
        result = self.run_scan(script)
        assert result.returncode != 0
        assert "不是一个Python脚本" in result.stderr
