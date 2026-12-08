"""Session-local workflow for a manually presented, two-view workpiece."""
from __future__ import annotations
from dataclasses import dataclass, field

STABLE_FRAMES = 3


@dataclass
class Inspection:
    number: int = 1
    views: dict = field(default_factory=dict)
    last_box: tuple = ()
    last_ng: bool | None = None
    count: int = 0
    last_time: float = 0
    history: list = field(default_factory=list)

    def reset_streak(self):
        self.count = 0
        self.last_box = ()
        self.last_ng = None

    def observe(self, box, ng, now, evidence):
        if len(self.views) == 2:
            return
        matches = False
        if self.last_box and now - self.last_time <= 3 and ng == self.last_ng:
            x, y, w, h = box
            a, b, c, d = self.last_box
            overlap = max(0, min(x+w, a+c)-max(x, a)) * max(0, min(y+h, b+d)-max(y, b))
            matches = overlap >= 0.75 * (w*h + c*d - overlap)
        self.count = self.count + 1 if matches else 1
        self.last_box, self.last_ng, self.last_time = box, ng, now
        if self.count >= STABLE_FRAMES:
            self.views["口部" if self.views else "侧面"] = (ng, evidence)
            self.reset_streak()
            if len(self.views) == 2:
                reject = any(result[0] for result in self.views.values())
                action = "NG · 模拟剔除" if reject else "OK · 模拟放行"
                self.history.append(f"第 {self.number} 件：{action}")
                self.history = self.history[-10:]

    def status(self, message):
        rows = [f"第 {self.number} 件（规则演示）"]
        for view, (ng, evidence) in self.views.items():
            rows.append(f"{view}：{'疑似缺陷' if ng else '未见明显异常'}，{evidence}")
        if len(self.views) == 2:
            rows.extend([self.history[-1], "换件后点击「下一件」。"])
        else:
            expected = "口部" if self.views else "侧面"
            rows.append(f"待检{expected} · {message} · 连续一致 {self.count}/{STABLE_FRAMES} 帧")
        return "\n".join(rows)
