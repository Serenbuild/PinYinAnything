# 0.6.0 整句对照记录

用相同的 30 句合成输入比较开发分支上的两个版本。0.6.0 代码提交后再拟定样例，没有按这 30 句调整本次预览包。以下是一次小样本观察，不能代表日常准确率。后续使用这些样例调整排序后，应另选新样本复测。

| 类别 | 0.4.0 首选 | 0.6.0 首选 | 0.4.0 前五 | 0.6.0 前五 |
| --- | ---: | ---: | ---: | ---: |
| 日常 | 8/10 | 9/10 | 9/10 | 9/10 |
| 办公 | 7/10 | 9/10 | 9/10 | 9/10 |
| 开发 | 4/10 | 7/10 | 7/10 | 9/10 |
| 总计 | 19/30 | 25/30 | 25/30 | 27/30 |

## 复测方法

分别检出 `1caa5ab`（0.4.0）和 `d03d184`（0.6.0）。在相应仓库根目录用 C++17 编译 Core/Engine.cpp、Core/Personal.cpp 及下列测试函数。每条从空会话开始，关闭个人学习和模糊音。逐键输入最后一个字母后比较候选，不计标点、手动选词和 UI 延迟。表中记录首选和目标名次，破折号表示目标未进入候选列表。

```cpp
#include "Core/Engine.hpp"
#include <algorithm>
#include <iostream>

void check(const pya::Lexicon& lex, const std::string& key, const std::string& expected) {
    pya::Session s;
    for (char c : key) s.key(c, lex);
    const auto& items = s.choices();
    auto target = std::find(items.begin(), items.end(), expected);
    std::cout << (items.empty() ? "-" : items.front()) << " "
              << (target == items.end() ? 0 : 1 + target - items.begin()) << "\n";
}
// Construct pya::Lexicon lex("Data") in main and call check for each row.
```

## 逐句结果

| 类别 | 输入 | 目标 | 0.4.0 首选 | 名次 | 0.6.0 首选 | 名次 |
| --- | --- | --- | --- | ---: | --- | ---: |
| 日常 | `jintianyoumeiyoushijian` | 今天有没有时间 | 今天有没有时间 | 1 | 今天有没有时间 | 1 |
| 日常 | `nizaijialihaishizaigongsi` | 你在家里还是在公司 | 你在家里还是在公司 | 1 | 你在家里还是在公司 | 1 |
| 日常 | `niwanshangyaobuyaoguolai` | 你晚上要不要过来 | 你晚上要不要过来 | 1 | 你晚上要不要过来 | 1 |
| 日常 | `mamahuidianhua` | 妈妈回电话 | 妈妈会电话 | 2 | 妈妈回电话 | 1 |
| 日常 | `wozailouxia` | 我在楼下 | 我在楼下 | 1 | 我在楼下 | 1 |
| 日常 | `ninengbangwoma` | 你能帮我吗 | 你能帮我吗 | 1 | 你能帮我吗 | 1 |
| 日常 | `woganggangxiaban` | 我刚刚下班 | 我刚刚下班 | 1 | 我刚刚下班 | 1 |
| 日常 | `nihaimeidaoma` | 你还没到吗 | 你还没到吗 | 1 | 你还没到吗 | 1 |
| 日常 | `mingtianwomenyiqichifan` | 明天我们一起吃饭 | 明天我们一起吃饭 | 1 | 明天我们一起吃饭 | 1 |
| 日常 | `woxianghebeikafei` | 我想喝杯咖啡 | 我想和北咖啡 | — | 我想和北咖啡 | — |
| 办公 | `keyifayifenwenjiangeiwoma` | 可以发一份文件给我吗 | 可以发一份文件给我吗 | 1 | 可以发一份文件给我吗 | 1 |
| 办公 | `xiawusandiankaihui` | 下午三点开会 | 下午三点开会 | 1 | 下午三点开会 | 1 |
| 办公 | `womenxiankanyixiashuju` | 我们先看一下数据 | 我们西安看一下数据 | 2 | 我们先看一下数据 | 1 |
| 办公 | `zhegegongnengshenmeshihoushangxian` | 这个功能什么时候上线 | 这个功能什么时候上线 | 1 | 这个功能什么时候上线 | 1 |
| 办公 | `xianquerenyixiaxuqiu` | 先确认一下需求 | 西安确认一下需求 | 2 | 先确认一下需求 | 1 |
| 办公 | `zhegefangankenengyouwenti` | 这个方案可能有问题 | 这个方案可能有问题 | 1 | 这个方案可能有问题 | 1 |
| 办公 | `zhouyishangwujidianfangbian` | 周一上午几点方便 | 周一上午几点方便 | 1 | 周一上午几点方便 | 1 |
| 办公 | `womenxiwangjinwanshangxian` | 我们希望今晚上线 | 我们希望今晚上线 | 1 | 我们希望今晚上线 | 1 |
| 办公 | `jidegengxindizhi` | 记得更新地址 | 己的更新地址 | — | 己的更新地址 | — |
| 办公 | `huiyiyijingjieshule` | 会议已经结束了 | 会议已经结束了 | 1 | 会议已经结束了 | 1 |
| 开发 | `bangwopaichayixiazhegewenti` | 帮我排查一下这个问题 | 帮我派查一下这个问题 | 3 | 帮我排查一下这个问题 | 1 |
| 开发 | `xiufuzhegecuowu` | 修复这个错误 | 修复这个错误 | 1 | 修复这个错误 | 1 |
| 开发 | `chongxinqidongfuwu` | 重新启动服务 | 重新起动服务 | — | 重新起动服务 | — |
| 开发 | `yijinghebingdaozhufenzhi` | 已经合并到主分支 | 已经合并到主分支 | 1 | 已经合并到主分支 | 1 |
| 开发 | `qingjianchayixiadaima` | 请检查一下代码 | 情见查一下代码 | — | 情检查一下代码 | 5 |
| 开发 | `zhegejiekoubaocuole` | 这个接口报错了 | 这个接口保错了 | 2 | 这个接口报错了 | 1 |
| 开发 | `jianchashujukulianjie` | 检查数据库连接 | 见查数据库连接 | — | 检查数据库连接 | 1 |
| 开发 | `keyichongshiyicima` | 可以重试一次吗 | 可以重试一次吗 | 1 | 可以重试一次吗 | 1 |
| 开发 | `qinggengxinwendang` | 请更新文档 | 情更新文档 | 5 | 情更新文档 | 5 |
| 开发 | `womenxuyaoyouhuaxingneng` | 我们需要优化性能 | 我们需要优化性能 | 1 | 我们需要优化性能 | 1 |

## 仍需改进

- “请检查”和“请更新”都能在第五位找到，句首祈使语的排序仍需改进。
- “喝杯咖啡”“记得更新”“启动服务”未进入候选列表。后续应核对口语搭配、常用词覆盖和搜索过程中保留的备选路径。
- 本表单独跟踪新增样本。固定 40 例、48 例上下文回归和内置词组的合成错拼测试各自单列，不混合计分。
