using System.Collections.Generic;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal interface IAlarmNotifableSTCodeGenerator
{
	string FbName { get; }

	string GetInstanceName(int iIndex);

	string GenerateCode(List<List<string>> codeTables);
}
