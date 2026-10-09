using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class BoxTreeRepairer : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private NWLEditor _editor;

	private int _i;

	public BoxTreeRepairer(NWLEditor editor, int i)
	{
		_editor = editor;
		_i = i;
		INetwork network = _editor.GetImplementationObject(bToModify: false).GetNetwork(i);
		for (int j = 0; j < network.NetworkItemCount; j++)
		{
			network.GetTree(j).Visit((IBoxTreeVisitor)(object)this);
		}
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		if ((int)ibtb.CallType == 0)
		{
			_editor.Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)ibtb).Id, 105553116266496L), 0), 0);
			_editor.ExecuteCommand(Common.GUID_COMMANDUPDATEPARAMS);
			_editor.ExecuteCommand(Common.GUID_COMMANDREMOVEUNUSEDPARAMS);
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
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

	public void Visit(IBoxTreeParallel ibtp)
	{
	}
}
