using System.Drawing;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AdditionalLatchVariableDiffNode : TitledDiffNode
{
	private int _iWhichLatchVariable;

	internal AdditionalLatchVariableDiffNode(int iWhichLatchVariable, Icon latchVarIcon)
		: base(string.Format(Strings.CompareAlarmLatchVar_Text, iWhichLatchVariable), latchVarIcon)
	{
		_iWhichLatchVariable = iWhichLatchVariable;
	}
}
