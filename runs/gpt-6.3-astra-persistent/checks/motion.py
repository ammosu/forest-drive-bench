"""量化鏡頭穩定度和方向盤轉角，偏移量用 3840 像素寬的原生投影換算。"""
import sys
import numpy as np

def check(path):
    rec = np.genfromtxt(path, names=True, delimiter=",")
    assert len(rec) == 9601 and np.all(np.diff(rec["z"]) > 0)
    assert np.isfinite(rec.view("float64")).all()
    print("travel %.2f m, driving %.1f to %.1f km/h" % (
        np.linalg.norm(np.diff(np.stack([rec[k] for k in "xyz"]), axis=1), axis=0).sum(),
        rec["speed"].min(), rec["speed"].max()))
    focal = 1920.0 / np.tan(np.deg2rad(46.5))
    for key in ("yaw", "aim", "roll", "gaze", "steering"):
        a = rec[key][::10]
        lo, hi = np.rad2deg([a.min(), a.max()])
        vel = np.diff(a) * focal
        acc = np.diff(vel)
        print(f"{key:10s}  {lo:+7.3f} to {hi:+7.3f} degrees. "
              f"|velocity| max {max(abs(vel)):.3f} px/frame. "
              f"|acceleration| p95 {np.quantile(abs(acc), .95):.3f}, max {max(abs(acc)):.3f} px/frame²")
        if key in ("yaw", "aim", "roll"):
            assert max(abs(vel)) < 16 and max(abs(acc)) < 6
    print("Vertical acceleration rms %.4f m/s², peak %.4f m/s²" % (
          np.mean(rec["bounce"]**2)**.5, np.abs(rec["bounce"]).max()))
    assert np.max(abs(rec["roll"])) < np.radians(1.5)

if __name__ == "__main__":
    check(sys.argv[1])
