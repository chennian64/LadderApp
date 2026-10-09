using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCMacroOnlineVarRefCollector : ISFCElementVisitor
{
	private SFCMacroCell _macroCell;

	private string _stInstancePath;

	private OnlineVarRefEventHandler _ehVarRef;

	private SFCGfxAdapter _adapater;

	public SFCMacroOnlineVarRefCollector(SFCMacroCell macroCell, string stInstancePath, OnlineVarRefEventHandler ehVarRef, SFCGfxAdapter adapter)
	{
		_macroCell = macroCell;
		_stInstancePath = stInstancePath;
		_ehVarRef = ehVarRef;
		_adapater = adapter;
	}

	private void AddMonitoring(SFCMacroCell cell, string stVariable)
	{
		if (_stInstancePath == null)
		{
			return;
		}
		string text = _stInstancePath + "." + stVariable;
		IVarRef varReference = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetVarReference(text);
		if (varReference.AddressInfo == null || varReference.GetFlag((VarRefFlag)2))
		{
			return;
		}
		IOnlineVarRef obj = APEnvironment.OnlineMgr.CreateWatch(varReference);
		IOnlineVarRef2 val = (IOnlineVarRef2)(object)((obj is IOnlineVarRef2) ? obj : null);
		if (val != null)
		{
			val.Tag = cell;
			cell.AddOnlineVarRef((IOnlineVarRef)(object)val);
			if (_ehVarRef != null)
			{
				((IOnlineVarRef)val).Changed += _ehVarRef;
			}
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < ((ISFCContainer)sfcbranch).Count; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		AddMonitoring(_macroCell, _adapater.GetNeutralString((ISFCItem)(object)sfcstep, ((ISFCElement)sfcstep).VariableName) + "._x");
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
