#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class RefactoringRemoveVariableVisitor : AbstractRefactoringVisitor
{
	private LList<ICFCItem> _items2Delete = new LList<ICFCItem>();

	private LList<Tuple<long, int>> _textsToDelete = new LList<Tuple<long, int>>();

	private LList<Tuple<long, long>> _parametersToDelete = new LList<Tuple<long, long>>();

	public RefactoringRemoveVariableVisitor(IDictionary<long, ICrossRefCollection> dict, ICFCImplementationObject impl)
		: base(dict, impl)
	{
	}

	protected override void DoActionFinal(ICFCImplementationObject item)
	{
		foreach (ICFCItem item2 in _items2Delete)
		{
			_impl.Items.Remove(item2);
		}
		foreach (Tuple<long, int> item3 in _textsToDelete)
		{
			ICFCItem obj = _impl.Find(item3.Item1);
			ICFCElement val = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
			if (val != null)
			{
				val.Texts.RemoveAt(item3.Item2);
			}
		}
		foreach (Tuple<long, long> item4 in _parametersToDelete)
		{
			ICFCItem obj2 = _impl.Find(item4.Item1);
			ICFCElement val2 = (ICFCElement)(object)((obj2 is ICFCElement) ? obj2 : null);
			if (val2 != null)
			{
				val2.Parameters.Remove(item4.Item2);
			}
		}
	}

	protected override void DoAction(ICFCText item)
	{
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		if (_crossRefsInUse == null)
		{
			return;
		}
		foreach (ICrossReferenceNode item2 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item2];
			IRefactoringRemoveVariableOperation removeVariableOperation = (IRefactoringRemoveVariableOperation)(object)((obj is IRefactoringRemoveVariableOperation) ? obj : null);
			Debug.Assert(((ICollection<ICrossReferenceNode>)_crossRefsInUse).Count == 1);
			ICFCItem val = null;
			if (item != null && ((ICFCItem)item).OwningList != null && ((ICFCItem)item).OwningList.Owner is ICFCItem)
			{
				object owner = ((ICFCItem)item).OwningList.Owner;
				val = (ICFCItem)((owner is ICFCItem) ? owner : null);
			}
			if (val is AbstractCFCElement abstractCFCElement)
			{
				int nIndexText = abstractCFCElement.Texts.IndexOf((ICFCItem)(object)item);
				if (abstractCFCElement is CFCBoxElement)
				{
					HandleBox(abstractCFCElement, nIndexText);
				}
				else if (abstractCFCElement is CFCComposerElement)
				{
					HandleComposer(abstractCFCElement, nIndexText);
				}
				else if (abstractCFCElement is CFCSelectorElement)
				{
					HandleSelector(abstractCFCElement, nIndexText);
				}
				else if (abstractCFCElement is CFCInputElement || abstractCFCElement is CFCOutputElement)
				{
					HandleInputOrOutput(abstractCFCElement, item2, removeVariableOperation);
				}
			}
		}
	}

	private void HandleText(ICFCText item, ICrossReferenceNode node, IRefactoringRemoveVariableOperation removeVariableOperation)
	{
		if (CanChangeText(item.Text, removeVariableOperation.Name, ST_REFACTOR, ((IMessage)node).PositionOffset, ((IMessage)node).Length))
		{
			ReplaceText(item, ST_REFACTOR, ((IMessage)node).PositionOffset, ((IMessage)node).Length);
			_bModified = true;
		}
	}

	private void HandleBox(AbstractCFCElement element, int nIndexText)
	{
		_bModified = true;
		if (nIndexText <= element.Inputs.Count - 1)
		{
			ICFCConnection inputConnection = element.GetInputConnection(nIndexText);
			Debug.Assert(inputConnection != null);
			_items2Delete.Add((ICFCItem)(object)inputConnection);
			_textsToDelete.Add(new Tuple<long, int>(element.Id, nIndexText));
			element.Inputs.RemoveAt(nIndexText);
			return;
		}
		foreach (ICFCConnection outputConnection in element.GetOutputConnections(nIndexText - element.Inputs.Count))
		{
			_items2Delete.Add((ICFCItem)(object)outputConnection);
		}
		_textsToDelete.Add(new Tuple<long, int>(element.Id, nIndexText));
		element.Outputs.RemoveAt(nIndexText - element.Inputs.Count);
	}

	private void HandleSelector(AbstractCFCElement element, int nIndexText)
	{
		_bModified = true;
		foreach (ICFCConnection outputConnection in element.GetOutputConnections(nIndexText - 1))
		{
			_items2Delete.Add((ICFCItem)(object)outputConnection);
		}
		_textsToDelete.Add(new Tuple<long, int>(element.Id, nIndexText));
		element.Outputs.RemoveAt(nIndexText - 1);
	}

	private void HandleComposer(AbstractCFCElement element, int nIndexText)
	{
		_bModified = true;
		ICFCConnection inputConnection = element.GetInputConnection(nIndexText);
		Debug.Assert(inputConnection != null);
		_items2Delete.Add((ICFCItem)(object)inputConnection);
		_textsToDelete.Add(new Tuple<long, int>(element.Id, nIndexText));
		element.Inputs.RemoveAt(nIndexText);
	}

	protected override void DoAction(ICFCElement item)
	{
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		if (_crossRefsInUse == null)
		{
			return;
		}
		AbstractCFCElement abstractCFCElement = item as AbstractCFCElement;
		foreach (ICrossReferenceNode item2 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item2];
			IRefactoringRemoveVariableOperation val = (IRefactoringRemoveVariableOperation)(object)((obj is IRefactoringRemoveVariableOperation) ? obj : null);
			_bModified = true;
			if (abstractCFCElement is CFCComposerElement)
			{
				for (int i = 0; i < abstractCFCElement.Texts.Count; i++)
				{
					ICFCItem obj2 = abstractCFCElement.Texts[i];
					if (((ICFCText)((obj2 is ICFCText) ? obj2 : null)).Text.Equals(val.Name, StringComparison.InvariantCultureIgnoreCase))
					{
						HandleComposer(abstractCFCElement, i);
					}
				}
			}
			else if (abstractCFCElement is CFCInputElement || abstractCFCElement is CFCOutputElement)
			{
				HandleInputOrOutput(abstractCFCElement, item2, val);
			}
			else if (abstractCFCElement is CFCBoxElement)
			{
				ICFCItem obj3 = abstractCFCElement.Texts[abstractCFCElement.Inputs.Count + abstractCFCElement.Outputs.Count + 1];
				HandleText((ICFCText)(object)((obj3 is ICFCText) ? obj3 : null), item2, val);
			}
		}
	}

	private void HandleInputOrOutput(AbstractCFCElement element, ICrossReferenceNode node, IRefactoringRemoveVariableOperation removeVariableOperation)
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Expected O, but got Unknown
		IPreCompileContext val = default(IPreCompileContext);
		IExprement obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).FindExpressionAtSourcePosition(node.AccessInfo.Position, (WhatToFind)3, ref val);
		IAssignmentExpression val2 = (IAssignmentExpression)(object)((obj is IAssignmentExpression) ? obj : null);
		ISignature4 val3 = (ISignature4)((ICompileContextCommon)val).GetSignature(node.AccessInfo.Position.ObjectGuid);
		if (val2 != null)
		{
			if (Common.PreCompileUtilities7.ExpressionHasSideEffects(val2.RValue, val3, (IPreCompileContext9)(object)((val is IPreCompileContext9) ? val : null)) || element is CFCInputElement)
			{
				ICFCItem obj2 = element.Texts[0];
				HandleText((ICFCText)(object)((obj2 is ICFCText) ? obj2 : null), node, removeVariableOperation);
				return;
			}
			if (element is CFCInputElement)
			{
				foreach (ICFCConnection outputConnection in element.GetOutputConnections(0))
				{
					_items2Delete.Add((ICFCItem)(object)outputConnection);
				}
			}
			else
			{
				ICFCConnection inputConnection = element.GetInputConnection(0);
				_items2Delete.Add((ICFCItem)(object)inputConnection);
			}
			_items2Delete.Add((ICFCItem)(object)element);
			_bModified = true;
		}
		else
		{
			ICFCItem obj3 = element.Texts[0];
			HandleText((ICFCText)(object)((obj3 is ICFCText) ? obj3 : null), node, removeVariableOperation);
		}
	}

	protected override void DoAction(ICFCParameter item)
	{
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		if (_crossRefsInUse != null)
		{
			ICFCItem val = null;
			if (item != null && ((ICFCItem)item).OwningList != null && ((ICFCItem)item).OwningList.Owner is ICFCItem)
			{
				object owner = ((ICFCItem)item).OwningList.Owner;
				val = (ICFCItem)((owner is ICFCItem) ? owner : null);
			}
			if (val is ICFCElement)
			{
				_bModified = true;
				_parametersToDelete.Add(new Tuple<long, long>(val.Id, ((ICFCItem)item).Id));
			}
		}
	}
}
