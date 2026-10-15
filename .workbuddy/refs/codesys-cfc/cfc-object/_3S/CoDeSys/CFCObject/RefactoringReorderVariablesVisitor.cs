using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

internal class RefactoringReorderVariablesVisitor : AbstractRefactoringVisitor
{
	private readonly VarFlag VARFLAG_INPUTS = (VarFlag)10;

	private readonly VarFlag VARFLAG_OUTPUTS = (VarFlag)4;

	public RefactoringReorderVariablesVisitor(IDictionary<long, ICrossRefCollection> dict, ICFCImplementationObject impl)
		: base(dict, impl)
	{
	}//IL_0004: Unknown result type (might be due to invalid IL or missing references)
	//IL_000c: Unknown result type (might be due to invalid IL or missing references)


	protected override void DoAction(ICFCElement item)
	{
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0114: Unknown result type (might be due to invalid IL or missing references)
		_dict.TryGetValue(((ICFCItem)item).Id, out _crossRefsInUse);
		if (_crossRefsInUse == null)
		{
			return;
		}
		AbstractCFCElement abstractCFCElement = item as AbstractCFCElement;
		foreach (ICrossReferenceNode item2 in (IEnumerable<ICrossReferenceNode>)_crossRefsInUse)
		{
			IRefactoringOperation obj = _crossRefsInUse[item2];
			IRefactoringReorderVariablesOperation val = (IRefactoringReorderVariablesOperation)(object)((obj is IRefactoringReorderVariablesOperation) ? obj : null);
			LList<Tuple<int, int>> lList = new LList<Tuple<int, int>>();
			LList<Tuple<int, int>> lList2 = new LList<Tuple<int, int>>();
			int num = 0;
			int num2 = 0;
			string[] texts = (from p in ((IEnumerable)abstractCFCElement.Texts).OfType<ICFCText>()
				select p.Text).ToArray();
			IDictionary<int, Rectangle> dictionary = new LDictionary<int, Rectangle>();
			IDictionary<int, Rectangle> dictionary2 = new LDictionary<int, Rectangle>();
			for (int i = 0; i < val.NewOrder.Count; i++)
			{
				IVariable val2 = val.NewOrder[i];
				if (val2.HasFlag(VARFLAG_INPUTS))
				{
					ICFCElement inputElement = GetInputElement(abstractCFCElement, num);
					if (inputElement is CFCInputElement)
					{
						dictionary[num] = ((ICFCItem)inputElement).Bounds;
					}
					CalculateIndices(val2.OrgName, texts, lList, num++, 0);
				}
				else if (val2.HasFlag(VARFLAG_OUTPUTS))
				{
					ICFCElement outputElement = GetOutputElement(abstractCFCElement, num2);
					if (outputElement is CFCOutputElement)
					{
						dictionary2[num2] = ((ICFCItem)outputElement).Bounds;
					}
					CalculateIndices(val2.OrgName, texts, lList2, num2++, abstractCFCElement.Inputs.Count);
				}
			}
			ReorderPins(abstractCFCElement.Inputs, lList);
			ReorderPins(abstractCFCElement.Outputs, lList2);
			RearrangeBuddies(abstractCFCElement, lList, lList2, dictionary, dictionary2);
			ReorderTexts(abstractCFCElement.Texts, lList, lList2);
			DeleteRoutingInformation(abstractCFCElement);
			_bModified = true;
		}
	}

	private void DeleteRoutingInformation(AbstractCFCElement element)
	{
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		if (!(_impl is ICFCRoutingImplementationObject))
		{
			return;
		}
		foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(_impl, (ICFCElement)(object)element))
		{
			CFCRoutingConnection cFCRoutingConnection = new CFCRoutingConnection();
			cFCRoutingConnection.ConnectionId = ((ICFCItem)associatedConnection).Id;
			cFCRoutingConnection.CorrespondingPageId = element.OwningPageId;
			((ICFCRoutingImplementationObject)_impl).RoutingPaths.RemoveConnection((ICFCRoutingConnection)(object)cFCRoutingConnection);
		}
	}

	private void ReorderPins(ICFCItemList pinList, LList<Tuple<int, int>> indices)
	{
		object obj = ((ICloneable)pinList).Clone();
		ICFCItemList val = (ICFCItemList)((obj is ICFCItemList) ? obj : null);
		pinList.Clear();
		foreach (Tuple<int, int> index in indices)
		{
			ICFCItem val2 = val[index.Item1];
			val2.OwningList = null;
			pinList.Add(val2);
		}
	}

	private void RearrangeBuddies(AbstractCFCElement element, IList<Tuple<int, int>> indicesInputs, IList<Tuple<int, int>> indicesOutputs, IDictionary<int, Rectangle> boundsInputs, IDictionary<int, Rectangle> boundsOutputs)
	{
		foreach (Tuple<int, int> indicesInput in indicesInputs)
		{
			ICFCElement inputElement = GetInputElement(element, indicesInput.Item2);
			Rectangle value = Rectangle.Empty;
			if (inputElement is CFCInputElement)
			{
				if (boundsInputs.TryGetValue(indicesInput.Item2, out value))
				{
					((ICFCItem)inputElement).Bounds = value;
				}
				else
				{
					((ICFCItem)inputElement).Bounds = new Rectangle(new Point(((ICFCItem)inputElement).Bounds.X, element.Bounds.Y + 2 + indicesInput.Item2), ((ICFCItem)inputElement).Bounds.Size);
				}
			}
		}
		foreach (Tuple<int, int> indicesOutput in indicesOutputs)
		{
			ICFCElement outputElement = GetOutputElement(element, indicesOutput.Item2);
			Rectangle value2 = Rectangle.Empty;
			if (outputElement is CFCOutputElement)
			{
				if (boundsOutputs.TryGetValue(indicesOutput.Item2, out value2))
				{
					((ICFCItem)outputElement).Bounds = value2;
				}
				else
				{
					((ICFCItem)outputElement).Bounds = new Rectangle(new Point(((ICFCItem)outputElement).Bounds.X, element.Bounds.Y + 2 + indicesOutput.Item2), ((ICFCItem)outputElement).Bounds.Size);
				}
			}
		}
	}

	private ICFCElement GetInputElement(AbstractCFCElement element, int nIndex)
	{
		ICFCConnection inputConnection = element.GetInputConnection(nIndex);
		if (inputConnection != null && inputConnection.SourcePin != null && ((ICFCItem)inputConnection.SourcePin).OwningList != null)
		{
			object owner = ((ICFCItem)inputConnection.SourcePin).OwningList.Owner;
			return (ICFCElement)((owner is ICFCElement) ? owner : null);
		}
		return null;
	}

	private ICFCElement GetOutputElement(AbstractCFCElement element, int nIndex)
	{
		IList<ICFCConnection> list = element.GetOutputConnections(nIndex).ToList();
		if (list.Count() == 1)
		{
			ICFCConnection val = list[0];
			if (val != null && val.DestinationPin != null && ((ICFCItem)val.DestinationPin).OwningList != null)
			{
				object owner = ((ICFCItem)val.DestinationPin).OwningList.Owner;
				return (ICFCElement)((owner is ICFCElement) ? owner : null);
			}
			return null;
		}
		return null;
	}

	private void ReorderTexts(ICFCItemList textList, IList<Tuple<int, int>> indicesInputs, IList<Tuple<int, int>> indicesOutputs)
	{
		int count = indicesInputs.Count;
		object obj = ((ICloneable)textList).Clone();
		ICFCItemList val = (ICFCItemList)((obj is ICFCItemList) ? obj : null);
		textList.Clear();
		ICFCItem val2 = null;
		foreach (Tuple<int, int> indicesInput in indicesInputs)
		{
			val2 = val[indicesInput.Item1];
			val2.OwningList = null;
			textList.Add(val2);
		}
		foreach (Tuple<int, int> indicesOutput in indicesOutputs)
		{
			val2 = val[indicesOutput.Item1 + count];
			val2.OwningList = null;
			textList.Add(val2);
		}
		val2 = val[indicesInputs.Count + indicesOutputs.Count];
		val2.OwningList = null;
		textList.Add(val2);
		val2 = val[indicesInputs.Count + indicesOutputs.Count + 1];
		val2.OwningList = null;
		textList.Add(val2);
	}

	private void CalculateIndices(string stCurrentVariable, string[] texts, IList<Tuple<int, int>> indicesList, int nIndex, int nPositionOffset)
	{
		int item = Array.IndexOf(texts, stCurrentVariable) - nPositionOffset;
		indicesList.Add(new Tuple<int, int>(item, nIndex));
	}
}
