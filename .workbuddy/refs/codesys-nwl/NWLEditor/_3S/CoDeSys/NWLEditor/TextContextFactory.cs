using System;

namespace _3S.CoDeSys.NWLEditor;

public class TextContextFactory
{
	private int _nProjectHandle;

	private Guid _ObjectGuid;

	private IAdapter _adapter;

	public TextContextFactory(IAdapter adapter, int nProjectHandle, Guid ObjectGuid)
	{
		_adapter = adapter;
		_nProjectHandle = nProjectHandle;
		_ObjectGuid = ObjectGuid;
	}

	public TextCellContext Create(ContextType type)
	{
		TextCellContext textCellContext = null;
		switch (type)
		{
		case ContextType.Empty:
			textCellContext = new EmptyTextCellContext();
			break;
		case ContextType.ILOperand:
			textCellContext = new ILOperandTextCellContext();
			textCellContext._bNoHelpButton = true;
			break;
		case ContextType.ILOperator:
			textCellContext = new ILOperatorTextCellContext();
			textCellContext._bNoHelpButton = true;
			break;
		case ContextType.Variable:
			textCellContext = new VariableTextCellContext();
			break;
		case ContextType.BoxType:
			textCellContext = new BoxTypeTextCellContext();
			break;
		case ContextType.BoxInstance:
			textCellContext = new BoxInstanceTextCellContext();
			break;
		case ContextType.Label:
			textCellContext = new LabelTextCellContext();
			break;
		default:
			textCellContext = new EmptyTextCellContext();
			break;
		}
		textCellContext?.Initialize(_adapter, _nProjectHandle, _ObjectGuid);
		return textCellContext;
	}
}
