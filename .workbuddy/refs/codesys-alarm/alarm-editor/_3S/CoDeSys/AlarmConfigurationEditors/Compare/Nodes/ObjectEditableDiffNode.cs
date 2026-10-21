#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class ObjectEditableDiffNode : EditableDiffNode
{
	internal ObjectEditableDiffNode(object value, ConfigurationEntry eConfigurationEntry)
		: base(value, eConfigurationEntry)
	{
	}

	internal ObjectEditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(value, eConfigurationEntry, assignmentDescription)
	{
	}

	public override bool EqualsFlat(IDiffGenericNode other)
	{
		if (!(other is ObjectEditableDiffNode objectEditableDiffNode))
		{
			return false;
		}
		object value = _value;
		IObject val = (IObject)((value is IObject) ? value : null);
		object value2 = objectEditableDiffNode._value;
		IObject val2 = (IObject)((value2 is IObject) ? value2 : null);
		if (val == null && val2 == null)
		{
			return true;
		}
		if (val != null && val2 != null)
		{
			return val.MetaObject.Name.Equals(val2.MetaObject.Name);
		}
		return false;
	}

	public override string GetString()
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		if (_value == null)
		{
			return Strings.CompareNone_Text;
		}
		if (_value is IObject)
		{
			return ((IObject)_value).MetaObject.Name;
		}
		Debug.Assert(condition: false, "ObjectEditableDiffNode with wrong value used");
		return "???";
	}
}
