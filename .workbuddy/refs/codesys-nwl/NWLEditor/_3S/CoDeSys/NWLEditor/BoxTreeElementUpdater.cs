using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BoxTreeElementUpdater : IBoxTreeVisitor2, IBoxTreeVisitor
{
	private long _id;

	private LDictionary<long, NWLTextCell> _elements;

	public BoxTreeElementUpdater(long id, LDictionary<long, NWLTextCell> elements)
	{
		_id = id;
		_elements = elements;
	}

	private void UpdateOperandElements(IOperand iop)
	{
		if (iop == null)
		{
			return;
		}
		IOperand5 val = (IOperand5)(object)((iop is IOperand5) ? iop : null);
		if (_id == -1 || _id == ((INWLItem)iop).Id)
		{
			if (_elements.TryGetValue(NWLElementPosition.Combine(((INWLItem)iop).Id, 0L), out var value))
			{
				value.Text = iop.OperandExpr;
			}
			else if (_elements.TryGetValue(NWLElementPosition.Combine(((INWLItem)iop).Id, 123145302310912L), out value))
			{
				value.Text = iop.Comment;
			}
			else if (_elements.TryGetValue(NWLElementPosition.Combine(((INWLItem)iop).Id, 158329674399744L), out value))
			{
				value.Text = ((val != null) ? val.TheAddress : iop.Address);
			}
			else if (_elements.TryGetValue(NWLElementPosition.Combine(((INWLItem)iop).Id, 140737488355328L), out value))
			{
				value.Text = ((val != null) ? val.TheSymbolComment : iop.SymbolComment);
			}
		}
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		UpdateOperandElements(ibto.Operand);
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		IBoxTree[] inputItemList = ibtb.InputItemList;
		IOperand[] list = ibtb.Outputs.List;
		for (int i = 0; i < list.Length; i++)
		{
			UpdateOperandElements(list[i]);
		}
		UpdateOperandElements(ibtb.Instance);
		if ((_id == -1 || _id == ((INWLItem)ibtb).Id) && _elements.TryGetValue(NWLElementPosition.Combine(((INWLItem)ibtb).Id, 0L), out var value))
		{
			value.Text = ibtb.BoxType;
		}
		for (int j = 0; j < inputItemList.Length; j++)
		{
			inputItemList[j].Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		IOperand[] list = ibta.Outputs.List;
		for (int i = 0; i < list.Length; i++)
		{
			UpdateOperandElements(list[i]);
		}
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
	}
}
