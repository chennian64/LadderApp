#define DEBUG
using System;
using System.Diagnostics;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class PrepareForceValueAction : AbstractAction
{
	private LList<long> _itemIds;

	private LList<ISignature2> _signs;

	private bool _bPrepare;

	private SinglePrepareForceValueAction[] _subActions;

	public override string Description => string.Empty;

	public PrepareForceValueAction(IHost host, long[] itemIds, Func<string, bool> callback)
		: base(host)
	{
		if (itemIds == null)
		{
			throw new ArgumentNullException("itemIds");
		}
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		_itemIds = new LList<long>();
		_signs = new LList<ISignature2>();
		_bPrepare = false;
		foreach (long num in itemIds)
		{
			ICFCItem obj = modifiableImplementationObject.Find(num);
			ICFCElement6 val = (ICFCElement6)(object)((obj is ICFCElement6) ? obj : null);
			if (val != null && val.CanForceValue)
			{
				_itemIds.Add(num);
				if (!val.Forced)
				{
					_bPrepare = true;
				}
			}
		}
		foreach (long itemId in _itemIds)
		{
			ICFCItem obj2 = modifiableImplementationObject.Find(itemId);
			ICFCElement6 val2 = (ICFCElement6)(object)((obj2 is ICFCElement6) ? obj2 : null);
			if (val2 != null)
			{
				ICFCItem obj3 = ((ICFCElement)val2).Texts[((ICFCElement)val2).Inputs.Count + ((ICFCElement)val2).Outputs.Count];
				ICFCText val3 = (ICFCText)(object)((obj3 is ICFCText) ? obj3 : null);
				Debug.Assert(val3 != null);
				ISignature2 val4 = null;
				ISignature obj4 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(_host.ProjectHandle, _host.ObjectGuid, val3.Text).FirstOrDefault();
				val4 = (ISignature2)(object)((obj4 is ISignature2) ? obj4 : null);
				if (_bPrepare && val4 != null && ((ISignature)val4).HasAttribute("reflection") && callback != null && !callback(val3.Text))
				{
					throw new OperationCanceledException("Canceled by user.");
				}
				if (_bPrepare)
				{
					_signs.Add(val4);
				}
				else
				{
					_signs.Add(null);
				}
			}
		}
		_subActions = new SinglePrepareForceValueAction[_itemIds.Count];
		Debug.Assert(_signs.Count == _itemIds.Count, "Arrays length not equal");
		for (int j = 0; j < _itemIds.Count; j++)
		{
			long num2 = _itemIds[j];
			ICFCItem obj5 = modifiableImplementationObject.Find(num2);
			ICFCElement6 val5 = (ICFCElement6)(object)((obj5 is ICFCElement6) ? obj5 : null);
			Debug.Assert(val5 != null);
			_subActions[j] = new SinglePrepareForceValueAction(host, val5, _signs[j], _bPrepare);
		}
	}

	public override object Undo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		SinglePrepareForceValueAction[] subActions = _subActions;
		for (int i = 0; i < subActions.Length; i++)
		{
			subActions[i].Undo(modifiableImplementationObject);
		}
		return _itemIds;
	}

	public override object Redo()
	{
		ICFCImplementationObject modifiableImplementationObject = GetModifiableImplementationObject();
		Debug.Assert(modifiableImplementationObject != null);
		SinglePrepareForceValueAction[] subActions = _subActions;
		for (int i = 0; i < subActions.Length; i++)
		{
			subActions[i].Redo(modifiableImplementationObject);
		}
		return _itemIds;
	}
}
