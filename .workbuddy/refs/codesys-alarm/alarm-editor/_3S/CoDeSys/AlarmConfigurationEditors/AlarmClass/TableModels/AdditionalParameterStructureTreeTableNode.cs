using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels.Renderer;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

internal sealed class AdditionalParameterStructureTreeTableNode : AlarmObjectTreeTableNode, ITreeTableNode
{
	private IStructureComponentAssignment _structureComponentAssignment;

	private AdditionalParameterStructureTreeTableModel _owningModel;

	internal IStructureComponentAssignment StructureComponentAssignment => _structureComponentAssignment;

	internal AdditionalParameterStructureTreeTableNode(IStructureComponentAssignment structureComponentAssignment, AdditionalParameterStructureTreeTableModel owningModel)
	{
		_structureComponentAssignment = structureComponentAssignment;
		_owningModel = owningModel;
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _owningModel.Sentinel.GetIndex(node);
	}

	public object GetValue(int nColumnIndex)
	{
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		object result = string.Empty;
		switch (nColumnIndex)
		{
		case 0:
			result = _structureComponentAssignment.LValue;
			break;
		case 1:
			result = _structureComponentAssignment.Type;
			break;
		case 2:
			result = _structureComponentAssignment.Mandatory;
			break;
		case 3:
			result = _structureComponentAssignment.RValue;
			break;
		}
		return result;
	}

	public bool IsEditable(int nColumnIndex)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		if (3 != nColumnIndex)
		{
			return false;
		}
		return StructureComponentTypeTreeTableViewRenderer.IsSupportedType(_structureComponentAssignment.Type);
	}

	public void SetValue(int nColumnIndex, object value)
	{
		int index = GetIndex(this);
		_owningModel.RaiseAdditionalParameterStructureChanged(this, index, nColumnIndex, value);
	}
}
