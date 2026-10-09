using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class ChangeTextAction : AbstractAction
{
	private long _idItem;

	private NWLTextType _nwltt;

	private string _stText;

	private string _stOldText;

	public override string Description => string.Empty;

	public ChangeTextAction(NWLEditor editor, int iIndexNW, long idItem, NWLTextType nwltt, string stText)
		: base(editor, iIndexNW)
	{
		_idItem = idItem;
		_nwltt = nwltt;
		_stText = stText;
		INWLImplementationObject implObj = GetImplObj(bWriteAccess: false);
		INWLItem item = GetItem(implObj);
		if (item != null)
		{
			_stOldText = GetItemText(item);
		}
	}

	private INWLImplementationObject GetImplObj(bool bWriteAccess)
	{
		if (bWriteAccess)
		{
			return GetModifiableImplObj();
		}
		return base.Editor.GetImplementationObject(bToModify: false);
	}

	private INWLItem GetItem(INWLImplementationObject implObj)
	{
		if (implObj == null)
		{
			return null;
		}
		return implObj.GetNetwork(base.IndexNW).GetItemById(_idItem);
	}

	private void SetItemText(INWLItem inwlitem, string stText)
	{
		switch (_nwltt)
		{
		case NWLTextType.Operand:
		{
			IOperand val2 = (IOperand)(object)((inwlitem is IOperand) ? inwlitem : null);
			if (val2 != null)
			{
				val2.OperandExpr = stText;
				base.Editor.Adapter.SetOperandEmptyPinIfParentIsBox(val2, string.IsNullOrEmpty(stText), GetImplObj(bWriteAccess: false).GetNetwork(base.IndexNW));
			}
			break;
		}
		case NWLTextType.OperandComment:
		{
			IOperand val6 = (IOperand)(object)((inwlitem is IOperand) ? inwlitem : null);
			if (val6 != null)
			{
				val6.Comment = stText;
			}
			break;
		}
		case NWLTextType.Label:
		{
			INetwork val8 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val8 != null)
			{
				val8.Label = stText;
			}
			break;
		}
		case NWLTextType.Title:
		{
			INetwork val4 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val4 != null)
			{
				val4.Title = stText;
			}
			break;
		}
		case NWLTextType.NetworkComment:
		{
			INetwork val9 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val9 != null)
			{
				val9.Comment = stText;
			}
			break;
		}
		case NWLTextType.BoxType:
		{
			IBoxTreeBox val7 = (IBoxTreeBox)(object)((inwlitem is IBoxTreeBox) ? inwlitem : null);
			if (val7 != null)
			{
				val7.BoxType = stText;
			}
			break;
		}
		case NWLTextType.ILOperator:
		{
			IILStatement val5 = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val5 != null)
			{
				val5.Operator = stText;
			}
			break;
		}
		case NWLTextType.ILPreFix:
		{
			IILStatement val3 = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val3 != null)
			{
				val3.PreFix = stText;
			}
			break;
		}
		case NWLTextType.ILPostFix:
		{
			IILStatement val = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val != null)
			{
				val.PostFix = stText;
			}
			break;
		}
		}
	}

	private string GetItemText(INWLItem inwlitem)
	{
		switch (_nwltt)
		{
		case NWLTextType.Operand:
		{
			IOperand val2 = (IOperand)(object)((inwlitem is IOperand) ? inwlitem : null);
			if (val2 != null)
			{
				return val2.OperandExpr;
			}
			break;
		}
		case NWLTextType.OperandComment:
		{
			IOperand val6 = (IOperand)(object)((inwlitem is IOperand) ? inwlitem : null);
			if (val6 != null)
			{
				return val6.Comment;
			}
			break;
		}
		case NWLTextType.Label:
		{
			INetwork val8 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val8 != null)
			{
				return val8.Label;
			}
			break;
		}
		case NWLTextType.Title:
		{
			INetwork val4 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val4 != null)
			{
				return val4.Title;
			}
			break;
		}
		case NWLTextType.NetworkComment:
		{
			INetwork val9 = (INetwork)(object)((inwlitem is INetwork) ? inwlitem : null);
			if (val9 != null)
			{
				return val9.Comment;
			}
			break;
		}
		case NWLTextType.BoxType:
		{
			IBoxTreeBox val7 = (IBoxTreeBox)(object)((inwlitem is IBoxTreeBox) ? inwlitem : null);
			if (val7 != null)
			{
				return val7.BoxType;
			}
			break;
		}
		case NWLTextType.ILOperator:
		{
			IILStatement val5 = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val5 != null)
			{
				return val5.Operator;
			}
			break;
		}
		case NWLTextType.ILPreFix:
		{
			IILStatement val3 = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val3 != null)
			{
				return val3.PreFix;
			}
			break;
		}
		case NWLTextType.ILPostFix:
		{
			IILStatement val = (IILStatement)(object)((inwlitem is IILStatement) ? inwlitem : null);
			if (val != null)
			{
				return val.PostFix;
			}
			break;
		}
		}
		return "";
	}

	public override object Undo()
	{
		INWLImplementationObject implObj = GetImplObj(bWriteAccess: true);
		INWLItem item = GetItem(implObj);
		if (item != null)
		{
			base.Adapter.SaveObjectCopy(implObj);
			if (!base.Adapter.PresentationConsistencyCheck(implObj))
			{
				return null;
			}
			SetItemText(item, _stOldText);
			INetwork network = base.Editor.GetImplementationObject(bToModify: false).GetNetwork(base.IndexNW);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			if (val != null && val.ILActive && _nwltt != NWLTextType.NetworkComment && _nwltt != NWLTextType.Label && _nwltt != NWLTextType.ILOperator && _nwltt != NWLTextType.Title)
			{
				base.Editor.UpdateElementContent(base.IndexNW, _idItem);
			}
			else
			{
				base.Editor.UpdateEditorContent(base.IndexNW, ((INWLItem)network).Id, (NetworkOperation)3);
			}
			INetwork network2 = implObj.GetNetwork(base.IndexNW);
			INetworkWithIL val2 = (INetworkWithIL)(object)((network2 is INetworkWithIL) ? network2 : null);
			if (val2 != null)
			{
				val2.ILValid = base.ILValid;
				val2.FBDValid = base.FBDValid;
			}
		}
		return null;
	}

	public override object Redo()
	{
		INWLImplementationObject implObj = GetImplObj(bWriteAccess: true);
		INWLItem item = GetItem(implObj);
		if (item != null)
		{
			base.Adapter.SaveObjectCopy(implObj);
			if (!base.Adapter.PresentationConsistencyCheck(implObj))
			{
				return null;
			}
			SetItemText(item, _stText);
			INetwork network = base.Editor.GetImplementationObject(bToModify: false).GetNetwork(base.IndexNW);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			InvalidateLanguage(val);
			if (val != null && val.ILActive && _nwltt != NWLTextType.NetworkComment && _nwltt != NWLTextType.Label && _nwltt != NWLTextType.ILOperator && _nwltt != NWLTextType.Title)
			{
				base.Editor.UpdateElementContent(base.IndexNW, _idItem);
			}
			else
			{
				base.Editor.UpdateEditorContent(base.IndexNW, ((INWLItem)network).Id, (NetworkOperation)3);
			}
		}
		return null;
	}

	public override void InvalidateLanguage(INetworkWithIL inwil)
	{
		if (inwil != null && _nwltt != NWLTextType.Label && _nwltt != NWLTextType.NetworkComment && _nwltt != NWLTextType.Title)
		{
			if (inwil.ILActive)
			{
				base.Adapter.InvalidateFBD(inwil);
			}
			else
			{
				base.Adapter.InvalidateIL(inwil);
			}
		}
	}
}
