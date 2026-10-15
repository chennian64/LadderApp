#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class SinglePrepareForceValueAction
{
	private IHost _host;

	private long _nItemId;

	private bool _bPrepare;

	private ISignature2 _sign;

	public SinglePrepareForceValueAction(IHost host, ICFCElement6 element, ISignature2 sign, bool bPrepare)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		if (element == null)
		{
			throw new ArgumentNullException("element");
		}
		_host = host;
		_nItemId = ((ICFCItem)element).Id;
		_bPrepare = bPrepare;
		_sign = sign;
	}

	public void Redo(ICFCImplementationObject implObj)
	{
		SetCanBeForcedValue(implObj);
	}

	public void Undo(ICFCImplementationObject implObj)
	{
		SetCanBeForcedValue(implObj);
	}

	private void SetCanBeForcedValue(ICFCImplementationObject implObj)
	{
		Debug.Assert(implObj != null);
		ICFCItem obj = implObj.Find(_nItemId);
		ICFCElement6 val = (ICFCElement6)(object)((obj is ICFCElement6) ? obj : null);
		Debug.Assert(val != null);
		val.Forced = _bPrepare;
		if (!_bPrepare || _sign == null)
		{
			return;
		}
		foreach (IVariable2 variable in from p in ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables(_sign)
			where ((IVariable)p).HasFlag((VarFlag)8)
			select p)
		{
			ICFCText val2 = ((IEnumerable)((ICFCElement)val).Texts).OfType<ICFCText>().FirstOrDefault((ICFCText p) => p.Text.Equals(((IVariable)variable).OrgName, StringComparison.InvariantCultureIgnoreCase));
			if (val2 == null)
			{
				continue;
			}
			int num = ((ICFCElement)val).Texts.IndexOf((ICFCItem)(object)val2);
			if (TypeGuidAttribute.FromObject((object)((ICFCElement)val).Inputs[num]).Guid != Common.GUID_VAR_IN_OUT_PIN)
			{
				ICFCItem obj2 = ((ICFCElement)val).Inputs[num];
				ICFCConnection val3 = Common.GetAssociatedConnections(implObj, (ICFCPin)(object)((obj2 is ICFCPin) ? obj2 : null)).FirstOrDefault();
				((ICFCElement)val).Inputs.RemoveAt(num);
				ICFCPin val4 = APEnvironment.CreateCFCInOutPin();
				((ICFCElement)val).Inputs.Insert(num, (ICFCItem)(object)val4);
				if (val3 != null)
				{
					val3.DestinationPin = val4;
				}
			}
		}
	}
}
