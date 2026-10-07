#pragma once
// 编辑器自动化自检（Task 8 依赖）：
//   ladderEditor --selftest <样例.ldproj>   加载样例执行完整链路验证
//   ladderEditor --selftest                 无参：程序内构造最小梯形图做链路冒烟
// 链路：加载 -> MainControl SaveJson -> CompileLadderToIR -> IrFromJson
//       -> ProjectDoc SaveToString -> LoadFromString 往返 -> 断言
// 全部通过打印 "SELFTEST OK" 并返回 0；任何断言失败打印 "SELFTEST FAILED" 返回 1。
class QString;

int RunSelfTest(const QString& samplePath);
// ESI 解析/清洗/非交互导入自检（0=通过）；--selftest 内部先于链路自检执行
int RunEsiSelfTest();
// EtherCAT 从站清单（网络组态拓扑）自检：站号重编 / 类别推断 / 工程文件往返
int RunEcatSlavesSelfTest();
