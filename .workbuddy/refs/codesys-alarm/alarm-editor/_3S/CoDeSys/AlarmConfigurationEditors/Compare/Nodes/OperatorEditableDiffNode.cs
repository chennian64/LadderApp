#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class OperatorEditableDiffNode : EditableDiffNode
{
	internal OperatorEditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(value, eConfigurationEntry, assignmentDescription)
	{
	}

	public override string GetString()
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Expected I4, but got Unknown
		if (_value == null)
		{
			return Strings.CompareNone_Text;
		}
		if (_value is Operator)
		{
			Operator val = (Operator)_value;
			string text = null;
			return (val - 175) switch
			{
				1 => ">", 
				3 => ">=", 
				0 => "<", 
				2 => "<=", 
				4 => "=", 
				5 => "<>", 
				_ => ((object)(Operator)(ref val)).ToString(), 
			};
		}
		Debug.Assert(condition: false, "OperatorEditableDiffNode with wrong value used");
		return "???";
	}
}
