#define DEBUG
using System;
using System.Collections;
using System.Collections.ObjectModel;
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCDiff
{
	private ISFCImplementationObject _implObjLeft;

	private ISFCImplementationObject _implObjRight;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bOpposeChanges;

	private IDiffItem[] _diffItems;

	private AcceptState[] _acceptStates;

	private LDictionary<long, int> _dictIdToIndexLeft;

	private LDictionary<long, int> _dictIdToIndexRight;

	private LDictionary<long, long> _changedLeft;

	private LDictionary<long, long> _changedRight;

	private int _nAdditionsCount;

	private int _nDeletionsCount;

	private int _nChangesCount;

	internal int AdditionsCount => _nAdditionsCount;

	internal int DeletionsCount => _nDeletionsCount;

	internal int ChangesCount => _nChangesCount;

	internal IDiffItem[] DiffItems => _diffItems;

	internal SFCDiff(ISFCImplementationObject implObjLeft, ISFCImplementationObject implObjRight, bool bIgnoreWhitespace, bool bIgnoreComments, bool bOpposeChanges)
	{
		if (implObjLeft == null)
		{
			throw new ArgumentNullException("implObjLeft");
		}
		if (implObjRight == null)
		{
			throw new ArgumentNullException("implObjRight");
		}
		_implObjLeft = implObjLeft;
		_implObjRight = implObjRight;
		_bIgnoreWhitespace = bIgnoreWhitespace;
		_bIgnoreComments = bIgnoreComments;
		_bOpposeChanges = bOpposeChanges;
		_dictIdToIndexLeft = new LDictionary<long, int>();
		_dictIdToIndexRight = new LDictionary<long, int>();
	}

	internal DiffState GetDiffState(int nVirtualLine)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		return _diffItems[nVirtualLine].DiffState;
	}

	internal AcceptState GetAcceptState(int nVirtualLine)
	{
		return _acceptStates[nVirtualLine];
	}

	internal void SetAcceptState(int nVirtualLine, AcceptState acceptState)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected I4, but got Unknown
		_ = _diffItems[nVirtualLine];
		_acceptStates[nVirtualLine] = (AcceptState)(int)acceptState;
	}

	internal void Calculate()
	{
		//IL_0120: Unknown result type (might be due to invalid IL or missing references)
		//IL_07f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_07fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_07fc: Unknown result type (might be due to invalid IL or missing references)
		//IL_07ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_0815: Expected I4, but got Unknown
		//IL_0271: Unknown result type (might be due to invalid IL or missing references)
		//IL_071e: Unknown result type (might be due to invalid IL or missing references)
		//IL_074b: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_0231: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e6: Unknown result type (might be due to invalid IL or missing references)
		_nAdditionsCount = 0;
		_nDeletionsCount = 0;
		_nChangesCount = 0;
		int num = 0;
		LList<IDiffItem> lList = new LList<IDiffItem>();
		CompareSegments(_implObjLeft.Root, _implObjRight.Root, lList, 0);
		while (num < lList.Count)
		{
			IDiffItem val = lList[num];
			object leftItem = val.LeftItem;
			ISFCElement val2 = (ISFCElement)((leftItem is ISFCElement) ? leftItem : null);
			object rightItem = val.RightItem;
			ISFCElement val3 = (ISFCElement)((rightItem is ISFCElement) ? rightItem : null);
			if (val2 is ISFCBranch && val3 is ISFCMacro)
			{
				IDiffItem value = (IDiffItem)(object)new SFCDiffItem(null, val3, (DiffState)2);
				IDiffItem item = (IDiffItem)(object)new SFCDiffItem(val2, null, (DiffState)1);
				lList[num] = value;
				lList.Insert(num + 1, item);
				continue;
			}
			if (val2 is ISFCMacro && val3 is ISFCBranch)
			{
				IDiffItem value2 = (IDiffItem)(object)new SFCDiffItem(null, val3, (DiffState)2);
				IDiffItem item2 = (IDiffItem)(object)new SFCDiffItem(val2, null, (DiffState)1);
				lList[num] = value2;
				lList.Insert(num + 1, item2);
				continue;
			}
			if (val2 is ISFCBranch && val3 is ISFCBranch)
			{
				int num2 = num;
				Guid guid = Guid.NewGuid();
				Guid guid2 = Guid.NewGuid();
				SFCTag leftItem2 = new SFCTag(SFCTagType.BranchStart, guid, val2);
				SFCTag rightItem2 = new SFCTag(SFCTagType.BranchStart, guid2, val3);
				IDiffItem value3 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem2, (ISFCElement)(object)rightItem2, val.DiffState);
				lList[num2] = value3;
				int segmentCount = ((ISFCBranch)((val2 is ISFCBranch) ? val2 : null)).SegmentCount;
				int segmentCount2 = ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).SegmentCount;
				int num3 = Math.Max(segmentCount, segmentCount2);
				for (int i = 0; i < num3; i++)
				{
					Guid guid3 = Guid.NewGuid();
					Guid guid4 = Guid.NewGuid();
					ISFCSegment val4 = ((i < segmentCount) ? ((ISFCBranch)((val2 is ISFCBranch) ? val2 : null)).GetSegment(i) : null);
					ISFCSegment val5 = ((i < segmentCount2) ? ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).GetSegment(i) : null);
					SFCTag sFCTag = new SFCTag(SFCTagType.BranchSegmentStart, guid3, (ISFCElement)(object)val4);
					SFCTag sFCTag2 = new SFCTag(SFCTagType.BranchSegmentStart, guid4, (ISFCElement)(object)val5);
					int index = (sFCTag2.Index = i);
					sFCTag.Index = index;
					DiffState diffState = (DiffState)0;
					if (val4 == null && val5 != null)
					{
						diffState = (DiffState)2;
					}
					else if (val4 != null && val5 == null)
					{
						diffState = (DiffState)1;
					}
					IDiffItem item3 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)sFCTag, (ISFCElement)(object)sFCTag2, diffState);
					lList.Insert(num2 + 1, item3);
					int num5 = CompareSegments(val4, val5, lList, num2 + 2);
					num2 += num5 + 2;
					SFCTag leftItem3 = new SFCTag(SFCTagType.BranchSegmentEnd, guid3, (ISFCElement)(object)val4);
					SFCTag rightItem3 = new SFCTag(SFCTagType.BranchSegmentEnd, guid4, (ISFCElement)(object)val5);
					IDiffItem item4 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem3, (ISFCElement)(object)rightItem3, diffState);
					lList.Insert(num2, item4);
				}
				num2++;
				SFCTag leftItem4 = new SFCTag(SFCTagType.BranchEnd, guid, val2);
				SFCTag rightItem4 = new SFCTag(SFCTagType.BranchEnd, guid2, val3);
				IDiffItem item5 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem4, (ISFCElement)(object)rightItem4, val.DiffState);
				lList.Insert(num2, item5);
			}
			else if (val2 is ISFCBranch && !(val3 is ISFCBranch))
			{
				int num6 = num;
				if (val3 != null)
				{
					IDiffItem value4 = (IDiffItem)(object)new SFCDiffItem(null, val3, (DiffState)2);
					lList[num6] = value4;
					num6++;
				}
				else
				{
					lList.RemoveAt(num6);
				}
				Guid guid5 = Guid.NewGuid();
				Guid guid6 = Guid.NewGuid();
				SFCTag leftItem5 = new SFCTag(SFCTagType.BranchStart, guid5, val2);
				SFCTag rightItem5 = new SFCTag(SFCTagType.BranchStart, guid6, null);
				IDiffItem item6 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem5, (ISFCElement)(object)rightItem5, (DiffState)1);
				lList.Insert(num6, item6);
				num6++;
				for (int j = 0; j < ((ISFCBranch)((val2 is ISFCBranch) ? val2 : null)).SegmentCount; j++)
				{
					Guid guid7 = Guid.NewGuid();
					Guid guid8 = Guid.NewGuid();
					ISFCSegment segment = ((ISFCBranch)((val2 is ISFCBranch) ? val2 : null)).GetSegment(j);
					ISFCSegment sfcSegmentRight = null;
					SFCTag sFCTag3 = new SFCTag(SFCTagType.BranchSegmentStart, guid7, (ISFCElement)(object)segment);
					SFCTag sFCTag4 = new SFCTag(SFCTagType.BranchSegmentStart, guid8, null);
					int index = (sFCTag4.Index = j);
					sFCTag3.Index = index;
					IDiffItem item7 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)sFCTag3, (ISFCElement)(object)sFCTag4, (DiffState)1);
					lList.Insert(num6++, item7);
					int num8 = CompareSegments(segment, sfcSegmentRight, lList, num6);
					num6 += num8;
					SFCTag leftItem6 = new SFCTag(SFCTagType.BranchSegmentEnd, guid7, (ISFCElement)(object)segment);
					SFCTag rightItem6 = new SFCTag(SFCTagType.BranchSegmentEnd, guid8, null);
					IDiffItem item8 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem6, (ISFCElement)(object)rightItem6, (DiffState)1);
					lList.Insert(num6, item8);
					num6++;
				}
				SFCTag leftItem7 = new SFCTag(SFCTagType.BranchEnd, guid5, val2);
				SFCTag rightItem7 = new SFCTag(SFCTagType.BranchEnd, guid6, null);
				IDiffItem item9 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem7, (ISFCElement)(object)rightItem7, (DiffState)1);
				lList.Insert(num6, item9);
			}
			else if (!(val2 is ISFCBranch) && val3 is ISFCBranch)
			{
				int num9 = num;
				if (val2 != null)
				{
					IDiffItem value5 = (IDiffItem)(object)new SFCDiffItem(val2, null, (DiffState)1);
					lList[num9] = value5;
					num9++;
				}
				else
				{
					lList.RemoveAt(num9);
				}
				Guid guid9 = Guid.NewGuid();
				Guid guid10 = Guid.NewGuid();
				SFCTag leftItem8 = new SFCTag(SFCTagType.BranchStart, guid9, null);
				SFCTag rightItem8 = new SFCTag(SFCTagType.BranchStart, guid10, val3);
				IDiffItem item10 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem8, (ISFCElement)(object)rightItem8, (DiffState)2);
				lList.Insert(num9, item10);
				num9++;
				for (int k = 0; k < ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).SegmentCount; k++)
				{
					Guid guid11 = Guid.NewGuid();
					Guid guid12 = Guid.NewGuid();
					ISFCSegment sfcSegmentLeft = null;
					ISFCSegment segment2 = ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).GetSegment(k);
					SFCTag sFCTag5 = new SFCTag(SFCTagType.BranchSegmentStart, guid11, null);
					SFCTag sFCTag6 = new SFCTag(SFCTagType.BranchSegmentStart, guid12, (ISFCElement)(object)segment2);
					int index = (sFCTag6.Index = k);
					sFCTag5.Index = index;
					IDiffItem item11 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)sFCTag5, (ISFCElement)(object)sFCTag6, (DiffState)2);
					lList.Insert(num9++, item11);
					int num11 = CompareSegments(sfcSegmentLeft, segment2, lList, num9);
					num9 += num11;
					SFCTag leftItem9 = new SFCTag(SFCTagType.BranchSegmentEnd, guid11, null);
					SFCTag rightItem9 = new SFCTag(SFCTagType.BranchSegmentEnd, guid12, (ISFCElement)(object)segment2);
					IDiffItem item12 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem9, (ISFCElement)(object)rightItem9, (DiffState)2);
					lList.Insert(num9, item12);
					num9++;
				}
				SFCTag leftItem10 = new SFCTag(SFCTagType.BranchEnd, guid9, null);
				SFCTag rightItem10 = new SFCTag(SFCTagType.BranchEnd, guid10, val3);
				IDiffItem item13 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem10, (ISFCElement)(object)rightItem10, (DiffState)2);
				lList.Insert(num9, item13);
			}
			else if (val2 is ISFCMacro && !(val3 is ISFCMacro))
			{
				if (val3 != null)
				{
					IDiffItem value6 = (IDiffItem)(object)new SFCDiffItem(null, val3, (DiffState)2);
					lList[num] = value6;
					num++;
				}
				else
				{
					lList.RemoveAt(num);
				}
				Guid guid13 = Guid.NewGuid();
				Guid guid14 = Guid.NewGuid();
				SFCTag leftItem11 = new SFCTag(SFCTagType.MacroStart, guid13, val2);
				SFCTag rightItem11 = new SFCTag(SFCTagType.MacroStart, guid14, null);
				IDiffItem item14 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem11, (ISFCElement)(object)rightItem11, (DiffState)1);
				lList.Insert(num, item14);
				SFCTag leftItem12 = new SFCTag(SFCTagType.MacroEnd, guid13, val2);
				SFCTag rightItem12 = new SFCTag(SFCTagType.MacroEnd, guid14, null);
				IDiffItem item15 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem12, (ISFCElement)(object)rightItem12, (DiffState)1);
				lList.Insert(num + 1, item15);
				CompareSegments(((ISFCMacro)((val2 is ISFCMacro) ? val2 : null)).GetSegment(), null, lList, num + 1);
			}
			else if (!(val2 is ISFCMacro) && val3 is ISFCMacro)
			{
				if (val2 != null)
				{
					IDiffItem value7 = (IDiffItem)(object)new SFCDiffItem(val2, null, (DiffState)1);
					lList[num] = value7;
					num++;
				}
				else
				{
					lList.RemoveAt(num);
				}
				Guid guid15 = Guid.NewGuid();
				Guid guid16 = Guid.NewGuid();
				SFCTag leftItem13 = new SFCTag(SFCTagType.MacroStart, guid15, null);
				SFCTag rightItem13 = new SFCTag(SFCTagType.MacroStart, guid16, val3);
				IDiffItem item16 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem13, (ISFCElement)(object)rightItem13, (DiffState)2);
				lList.Insert(num, item16);
				SFCTag leftItem14 = new SFCTag(SFCTagType.MacroEnd, guid15, null);
				SFCTag rightItem14 = new SFCTag(SFCTagType.MacroEnd, guid16, val3);
				IDiffItem item17 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem14, (ISFCElement)(object)rightItem14, (DiffState)2);
				lList.Insert(num + 1, item17);
				CompareSegments(null, ((ISFCMacro)((val3 is ISFCMacro) ? val3 : null)).GetSegment(), lList, num + 1);
			}
			else if (val2 is ISFCMacro && val3 is ISFCMacro)
			{
				Guid guid17 = Guid.NewGuid();
				Guid guid18 = Guid.NewGuid();
				SFCTag leftItem15 = new SFCTag(SFCTagType.MacroStart, guid17, val2);
				SFCTag rightItem15 = new SFCTag(SFCTagType.MacroStart, guid18, val3);
				IDiffItem value8 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem15, (ISFCElement)(object)rightItem15, val.DiffState);
				lList[num] = value8;
				SFCTag leftItem16 = new SFCTag(SFCTagType.MacroEnd, guid17, val2);
				SFCTag rightItem16 = new SFCTag(SFCTagType.MacroEnd, guid18, val3);
				IDiffItem item18 = (IDiffItem)(object)new SFCDiffItem((ISFCElement)(object)leftItem16, (ISFCElement)(object)rightItem16, val.DiffState);
				lList.Insert(num + 1, item18);
				CompareSegments(((ISFCMacro)((val2 is ISFCMacro) ? val2 : null)).GetSegment(), ((ISFCMacro)((val3 is ISFCMacro) ? val3 : null)).GetSegment(), lList, num + 1);
			}
			num++;
		}
		if (lList.Count > 0)
		{
			_diffItems = lList.ToArray();
			_acceptStates = (AcceptState[])(object)new AcceptState[_diffItems.Length];
		}
		if (_diffItems == null)
		{
			return;
		}
		for (int l = 0; l < _diffItems.Length; l++)
		{
			IDiffItem val6 = _diffItems[l];
			if (!(val6.LeftItem is SFCTag { TagType: not SFCTagType.MacroStart }))
			{
				DiffState diffState2 = val6.DiffState;
				switch (diffState2 - 1)
				{
				case 0:
					_nAdditionsCount++;
					break;
				case 3:
					_nChangesCount++;
					break;
				case 1:
					_nDeletionsCount++;
					break;
				}
			}
		}
	}

	internal int CompareSegments(ISFCSegment sfcSegmentLeft, ISFCSegment sfcSegmentRight, LList<IDiffItem> diffItemsSegment, int nInsertPos)
	{
		if (diffItemsSegment == null)
		{
			return 0;
		}
		ReadOnlyCollection<ISFCElement> readOnlyCollection = SeparateSFCElements(sfcSegmentLeft);
		ReadOnlyCollection<ISFCElement> readOnlyCollection2 = SeparateSFCElements(sfcSegmentRight);
		IDiffEngine val = APEnvironment.CreateDiffEngine();
		IDiffComparer val2 = APEnvironment.CreateSFCElementsComparer();
		if (val != null && val2 != null)
		{
			IDiffItem[] array = val.Compare((IList)readOnlyCollection, (IList)readOnlyCollection2, val2, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
			if (array != null)
			{
				diffItemsSegment.InsertRange(nInsertPos, array);
			}
			return array.Length;
		}
		return 0;
	}

	internal IDiffItem[] CompareAttributes(ISFCElement sfcElementLeft, ISFCElement sfcElementRight)
	{
		ReadOnlyCollection<ISFCAttribute> sFCAttributes = GetSFCAttributes(sfcElementLeft);
		ReadOnlyCollection<ISFCAttribute> sFCAttributes2 = GetSFCAttributes(sfcElementRight);
		IDiffItem[] result = (IDiffItem[])(object)new IDiffItem[0];
		IDiffEngine val = APEnvironment.CreateDiffEngine();
		IDiffComparer val2 = APEnvironment.CreateSFCAttributesComparer();
		if (val != null && val2 != null)
		{
			result = val.Compare((IList)sFCAttributes, (IList)sFCAttributes2, val2, _bIgnoreWhitespace, _bIgnoreComments, true, _bOpposeChanges);
		}
		return result;
	}

	internal int GetLeftDiffIndex(long id, bool bChangesAllowed)
	{
		int value2;
		if (_changedLeft.TryGetValue(id, out var value) && bChangesAllowed)
		{
			if (_dictIdToIndexLeft.TryGetValue(value, out value2))
			{
				return value2;
			}
		}
		else if (_dictIdToIndexLeft.TryGetValue(id, out value2))
		{
			return value2;
		}
		return -1;
	}

	internal int GetRightDiffIndex(long id, bool bChangesAllowed)
	{
		int value2;
		if (_changedRight.TryGetValue(id, out var value) && bChangesAllowed)
		{
			if (_dictIdToIndexRight.TryGetValue(value, out value2))
			{
				return value2;
			}
		}
		else if (_dictIdToIndexRight.TryGetValue(id, out value2))
		{
			return value2;
		}
		return -1;
	}

	private ReadOnlyCollection<ISFCElement> SeparateSFCElements(ISFCSegment sfcSegment)
	{
		LList<ISFCElement> lList = new LList<ISFCElement>();
		if (sfcSegment != null)
		{
			SFCElementSeparator sFCElementSeparator = new SFCElementSeparator(sfcSegment);
			((ISFCElement)sfcSegment).Accept((ISFCElementVisitor)(object)sFCElementSeparator);
			lList.AddRange(sFCElementSeparator.Elements);
		}
		return lList.AsReadOnly();
	}

	private ReadOnlyCollection<ISFCAttribute> GetSFCAttributes(ISFCElement sfcElement)
	{
		LList<ISFCAttribute> lList = new LList<ISFCAttribute>();
		lList.AddRange(((ISFCAttributeContainer)sfcElement).Attributes);
		return lList.AsReadOnly();
	}

	internal int GetVirtualElementsCount()
	{
		return _diffItems.Length;
	}

	internal void RemoveSegmentContent(ISFCSegment sfcSegment)
	{
		while (sfcSegment.ElementCount > 0)
		{
			sfcSegment.RemoveElement(0);
		}
	}

	internal void RemoveActionAssociations(ISFCStep sfcStep)
	{
		while (sfcStep.ActionCount > 0)
		{
			sfcStep.RemoveActionAssociation(0);
		}
	}

	internal void RemoveSegments(ISFCBranch sfcBranch)
	{
		while (sfcBranch.SegmentCount > 0)
		{
			sfcBranch.RemoveSegment(0);
		}
	}

	internal ISFCImplementationObject CreateVirtualSFCImplObj(bool bLeft)
	{
		LStack<ISFCElement> lStack = new LStack<ISFCElement>();
		ISFCImplementationObject val;
		if (bLeft)
		{
			object obj = ((ICloneable)_implObjLeft).Clone();
			val = (ISFCImplementationObject)((obj is ISFCImplementationObject) ? obj : null);
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_implObjLeft).OwnerObject;
			_dictIdToIndexLeft = new LDictionary<long, int>();
			_changedLeft = new LDictionary<long, long>();
		}
		else
		{
			object obj2 = ((ICloneable)_implObjRight).Clone();
			val = (ISFCImplementationObject)((obj2 is ISFCImplementationObject) ? obj2 : null);
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)_implObjRight).OwnerObject;
			_dictIdToIndexRight = new LDictionary<long, int>();
			_changedRight = new LDictionary<long, long>();
		}
		RemoveSegmentContent(val.Root);
		int i = 0;
		lStack.Push((ISFCElement)(object)val.Root);
		for (; i < _diffItems.Length; i++)
		{
			ISFCElement val2 = null;
			ISFCElement val3 = null;
			if (bLeft)
			{
				val2 = GetVirtualLeftSFCElement(i);
				val3 = GetVirtualRightSFCElement(i);
			}
			else
			{
				val2 = GetVirtualRightSFCElement(i);
				val3 = GetVirtualLeftSFCElement(i);
			}
			if (val2 == null)
			{
				val2 = val3;
			}
			Debug.Assert(val2 != null);
			if (val2 == null)
			{
				continue;
			}
			if (val2 is SFCTag)
			{
				SFCTag sFCTag = val2 as SFCTag;
				if (sFCTag.TagType == SFCTagType.MacroStart)
				{
					ISFCElement element = sFCTag.Element;
					object obj3 = ((ICloneable)((element is ISFCMacro) ? element : null)).Clone();
					ISFCMacro val4 = (ISFCMacro)((obj3 is ISFCMacro) ? obj3 : null);
					ISFCSegment segment = val4.GetSegment();
					Debug.Assert(segment != null);
					RemoveSegmentContent(segment);
					ISFCElement obj4 = lStack.Peek();
					AppendElement((ISFCSegment)(object)((obj4 is ISFCSegment) ? obj4 : null), (ISFCSegmentElement)(object)val4, i, bLeft);
					lStack.Push((ISFCElement)(object)segment);
				}
				else if (sFCTag.TagType == SFCTagType.MacroEnd)
				{
					lStack.Pop();
				}
				else if (sFCTag.TagType == SFCTagType.BranchStart)
				{
					ISFCElement element2 = sFCTag.Element;
					object obj5 = ((ICloneable)((element2 is ISFCBranch) ? element2 : null)).Clone();
					ISFCBranch val5 = (ISFCBranch)((obj5 is ISFCBranch) ? obj5 : null);
					RemoveSegments(val5);
					ISFCElement obj6 = lStack.Peek();
					AppendElement((ISFCSegment)(object)((obj6 is ISFCSegment) ? obj6 : null), (ISFCSegmentElement)(object)val5, i, bLeft);
					lStack.Push((ISFCElement)(object)val5);
				}
				else if (sFCTag.TagType == SFCTagType.BranchEnd)
				{
					Debug.Assert(lStack.Peek() is ISFCBranch);
					lStack.Pop();
				}
				else if (sFCTag.TagType == SFCTagType.BranchSegmentStart)
				{
					_ = sFCTag.Index;
					Debug.Assert(lStack.Peek() is ISFCBranch);
					ISFCElement element3 = sFCTag.Element;
					object obj7 = ((ICloneable)((element3 is ISFCSegment) ? element3 : null)).Clone();
					ISFCSegment val6 = (ISFCSegment)((obj7 is ISFCSegment) ? obj7 : null);
					RemoveSegmentContent(val6);
					ISFCElement obj8 = lStack.Peek();
					AppendSegment((ISFCBranch)(object)((obj8 is ISFCBranch) ? obj8 : null), val6, i, bLeft);
					lStack.Push((ISFCElement)(object)val6);
				}
				else if (sFCTag.TagType == SFCTagType.BranchSegmentEnd)
				{
					lStack.Pop();
				}
			}
			else if (val2 is ISFCStep)
			{
				object obj9 = ((ICloneable)val2).Clone();
				ISFCStep val7 = (ISFCStep)((obj9 is ISFCStep) ? obj9 : null);
				RemoveActionAssociations(val7);
				ISFCElement obj10 = lStack.Peek();
				AppendElement((ISFCSegment)(object)((obj10 is ISFCSegment) ? obj10 : null), (ISFCSegmentElement)(object)val7, i, bLeft);
			}
			else if (val2 is ISFCActionAssociation)
			{
				ISFCElement obj11 = lStack.Peek();
				ISFCSegment sfcSegment = (ISFCSegment)(object)((obj11 is ISFCSegment) ? obj11 : null);
				ISFCStep lastStepOfSegment = GetLastStepOfSegment(sfcSegment);
				Debug.Assert(lastStepOfSegment != null);
				object obj12 = ((ICloneable)val2).Clone();
				ISFCActionAssociation sfcActionAssociationToAppend = (ISFCActionAssociation)((obj12 is ISFCActionAssociation) ? obj12 : null);
				AppendActionAssociation(lastStepOfSegment, sfcActionAssociationToAppend, i, bLeft);
			}
			else
			{
				object obj13 = ((ICloneable)val2).Clone();
				ISFCElement val8 = (ISFCElement)((obj13 is ISFCElement) ? obj13 : null);
				ISFCElement obj14 = lStack.Peek();
				AppendElement((ISFCSegment)(object)((obj14 is ISFCSegment) ? obj14 : null), (ISFCSegmentElement)(object)((val8 is ISFCSegmentElement) ? val8 : null), i, bLeft);
			}
		}
		return val;
	}

	private ISFCStep GetLastStepOfSegment(ISFCSegment sfcSegment)
	{
		Debug.Assert(sfcSegment != null);
		for (int num = sfcSegment.ElementCount - 1; num >= 0; num--)
		{
			ISFCSegmentElement element = sfcSegment.GetElement(num);
			ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			if (val != null)
			{
				return val;
			}
		}
		return null;
	}

	private void AppendElement(ISFCSegment sfcSegment, ISFCSegmentElement sfcElementToAppend, int nDiffLine, bool bLeft)
	{
		Debug.Assert(sfcSegment != null);
		Debug.Assert(sfcElementToAppend != null);
		long id = ((ISFCItem)sfcElementToAppend).Id;
		sfcSegment.AppendElement(sfcElementToAppend);
		long id2 = ((ISFCItem)sfcSegment.GetElement(sfcSegment.ElementCount - 1)).Id;
		if (bLeft)
		{
			_dictIdToIndexLeft.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedLeft.Add(id, id2);
			}
		}
		else
		{
			_dictIdToIndexRight.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedRight.Add(id, id2);
			}
		}
	}

	private void AppendSegment(ISFCBranch sfcBranch, ISFCSegment sfcSegmentToAppend, int nDiffLine, bool bLeft)
	{
		Debug.Assert(sfcBranch != null);
		Debug.Assert(sfcSegmentToAppend != null);
		long id = ((ISFCItem)sfcSegmentToAppend).Id;
		sfcBranch.AppendSegment(sfcSegmentToAppend);
		long id2 = ((ISFCItem)sfcBranch.GetSegment(sfcBranch.SegmentCount - 1)).Id;
		if (bLeft)
		{
			_dictIdToIndexLeft.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedLeft.Add(id, id2);
			}
		}
		else
		{
			_dictIdToIndexRight.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedRight.Add(id, id2);
			}
		}
	}

	private void AppendActionAssociation(ISFCStep sfcStep, ISFCActionAssociation sfcActionAssociationToAppend, int nDiffLine, bool bLeft)
	{
		Debug.Assert(sfcStep != null);
		Debug.Assert(sfcActionAssociationToAppend != null);
		long id = ((ISFCItem)sfcActionAssociationToAppend).Id;
		sfcStep.AppendActionAssociation(sfcActionAssociationToAppend);
		long id2 = ((ISFCItem)sfcStep.GetActionAssociation(sfcStep.ActionCount - 1)).Id;
		if (bLeft)
		{
			_dictIdToIndexLeft.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedLeft.Add(id, id2);
			}
		}
		else
		{
			_dictIdToIndexRight.Add(id2, nDiffLine);
			if (id2 != id)
			{
				_changedRight.Add(id, id2);
			}
		}
	}

	internal ISFCElement GetVirtualLeftSFCElement(int nIndex)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected I4, but got Unknown
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d5: Expected O, but got Unknown
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Expected O, but got Unknown
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_003d: Invalid comparison between Unknown and I4
		//IL_00ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Invalid comparison between Unknown and I4
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Invalid comparison between Unknown and I4
		//IL_00b5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Expected O, but got Unknown
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Expected O, but got Unknown
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Expected O, but got Unknown
		IDiffItem val = _diffItems[nIndex];
		DiffState diffState = val.DiffState;
		switch ((int)diffState)
		{
		case 1:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 == 0 || (int)val2 == 1)
			{
				return (ISFCElement)val.LeftItem;
			}
			Debug.Fail("Unexpected accept-state");
			return null;
		}
		case 4:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					if (val.RightItem != null)
					{
						return (ISFCElement)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.LeftItem != null)
			{
				return (ISFCElement)val.LeftItem;
			}
			return null;
		}
		case 2:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					return (ISFCElement)val.RightItem;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			return null;
		}
		case 0:
			return (ISFCElement)val.LeftItem;
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}

	internal ISFCElement GetVirtualRightSFCElement(int nIndex)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected I4, but got Unknown
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Expected O, but got Unknown
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Expected O, but got Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Invalid comparison between Unknown and I4
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0094: Expected O, but got Unknown
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Expected O, but got Unknown
		IDiffItem val = _diffItems[nIndex];
		DiffState diffState = val.DiffState;
		switch ((int)diffState)
		{
		case 1:
			return null;
		case 2:
			if (val.RightItem != null)
			{
				return (ISFCElement)val.RightItem;
			}
			return null;
		case 0:
			if (val.RightItem == null)
			{
				return null;
			}
			return (ISFCElement)val.RightItem;
		case 4:
		{
			AcceptState val2 = _acceptStates[nIndex];
			if ((int)val2 != 0)
			{
				if ((int)val2 == 1)
				{
					if (val.RightItem != null)
					{
						return (ISFCElement)val.RightItem;
					}
					return null;
				}
				Debug.Fail("Unexpected accept-state");
				return null;
			}
			if (val.RightItem != null)
			{
				return (ISFCElement)val.RightItem;
			}
			return null;
		}
		default:
			Debug.Fail("Unexpected diff-state");
			return null;
		}
	}

	internal IDiffItem GetDiffItem(int nIndex)
	{
		if (nIndex < _diffItems.Length)
		{
			return _diffItems[nIndex];
		}
		return null;
	}

	internal IDiffItem GetDiffItem(ISFCElement sfcElement, bool bLeft, out AcceptState acceptState, out int nIndex)
	{
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		nIndex = -1;
		nIndex = (bLeft ? GetLeftDiffIndex(((ISFCItem)sfcElement).Id, bChangesAllowed: false) : GetRightDiffIndex(((ISFCItem)sfcElement).Id, bChangesAllowed: false));
		Debug.Assert(nIndex != -1);
		IDiffItem val = _diffItems[nIndex];
		acceptState = _acceptStates[nIndex];
		if (val.LeftItem is SFCTag && (val.LeftItem as SFCTag).TagType == SFCTagType.MacroStart)
		{
			SFCTag obj = val.LeftItem as SFCTag;
			SFCTag sFCTag = val.RightItem as SFCTag;
			Debug.Assert(sFCTag != null);
			Debug.Assert(sFCTag.TagType == SFCTagType.MacroStart);
			return (IDiffItem)(object)new SFCDiffItem(obj.Element, sFCTag.Element, val.DiffState);
		}
		return val;
	}

	internal void ResultingObject(ISFCImplementationObject implObj)
	{
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_008d: Invalid comparison between Unknown and I4
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Invalid comparison between Unknown and I4
		//IL_00ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f0: Invalid comparison between Unknown and I4
		LStack<ISFCElement> lStack = new LStack<ISFCElement>();
		_dictIdToIndexLeft = new LDictionary<long, int>();
		_changedLeft = new LDictionary<long, long>();
		RemoveSegmentContent(implObj.Root);
		int i = 0;
		lStack.Push((ISFCElement)(object)implObj.Root);
		LList<long> lList = new LList<long>();
		for (; i < _diffItems.Length; i++)
		{
			ISFCElement val = null;
			ISFCElement val2 = null;
			IDiffItem val3 = _diffItems[i];
			AcceptState val4 = _acceptStates[i];
			object leftItem = val3.LeftItem;
			val = (ISFCElement)((leftItem is ISFCElement) ? leftItem : null);
			object rightItem = val3.RightItem;
			val2 = (ISFCElement)((rightItem is ISFCElement) ? rightItem : null);
			if ((int)val4 != 0)
			{
				if ((int)val4 == 1)
				{
					if ((int)val3.DiffState == 1)
					{
						if (!(val is SFCTag) || ((val as SFCTag).TagType != SFCTagType.BranchStart && (val as SFCTag).TagType != SFCTagType.BranchSegmentStart && (val as SFCTag).TagType != SFCTagType.BranchEnd && (val as SFCTag).TagType != SFCTagType.BranchSegmentEnd))
						{
							if (val is SFCTag && (val as SFCTag).TagType == SFCTagType.MacroStart)
							{
								lList.Add(((ISFCItem)(val as SFCTag).Element).Id);
							}
							else if (!(val is SFCTag) || (val as SFCTag).TagType != SFCTagType.MacroEnd)
							{
								val = null;
							}
						}
					}
					else
					{
						val = val2;
					}
				}
			}
			else if ((int)val3.DiffState == 2)
			{
				val = ((!(val is SFCTag) || ((val as SFCTag).TagType != SFCTagType.BranchStart && (val as SFCTag).TagType != SFCTagType.BranchSegmentStart && (val as SFCTag).TagType != SFCTagType.BranchEnd && (val as SFCTag).TagType != SFCTagType.BranchSegmentEnd)) ? null : val2);
			}
			if (val == null)
			{
				continue;
			}
			if (val is SFCTag)
			{
				SFCTag sFCTag = val as SFCTag;
				if (sFCTag.TagType == SFCTagType.MacroStart)
				{
					ISFCElement element = sFCTag.Element;
					object obj = ((ICloneable)((element is ISFCMacro) ? element : null)).Clone();
					ISFCMacro val5 = (ISFCMacro)((obj is ISFCMacro) ? obj : null);
					ISFCSegment segment = val5.GetSegment();
					Debug.Assert(segment != null);
					RemoveSegmentContent(segment);
					ISFCElement obj2 = lStack.Peek();
					AppendElement((ISFCSegment)(object)((obj2 is ISFCSegment) ? obj2 : null), (ISFCSegmentElement)(object)val5, i, bLeft: true);
					lStack.Push((ISFCElement)(object)segment);
				}
				else if (sFCTag.TagType == SFCTagType.MacroEnd)
				{
					lStack.Pop();
				}
				else if (sFCTag.TagType == SFCTagType.BranchStart)
				{
					ISFCElement element2 = sFCTag.Element;
					object obj3 = ((ICloneable)((element2 is ISFCBranch) ? element2 : null)).Clone();
					ISFCBranch val6 = (ISFCBranch)((obj3 is ISFCBranch) ? obj3 : null);
					RemoveSegments(val6);
					ISFCElement obj4 = lStack.Peek();
					AppendElement((ISFCSegment)(object)((obj4 is ISFCSegment) ? obj4 : null), (ISFCSegmentElement)(object)val6, i, bLeft: true);
					lStack.Push((ISFCElement)(object)val6);
				}
				else if (sFCTag.TagType == SFCTagType.BranchEnd)
				{
					Debug.Assert(lStack.Peek() is ISFCBranch);
					lStack.Pop();
				}
				else if (sFCTag.TagType == SFCTagType.BranchSegmentStart)
				{
					_ = sFCTag.Index;
					Debug.Assert(lStack.Peek() is ISFCBranch);
					ISFCElement element3 = sFCTag.Element;
					object obj5 = ((ICloneable)((element3 is ISFCSegment) ? element3 : null)).Clone();
					ISFCSegment val7 = (ISFCSegment)((obj5 is ISFCSegment) ? obj5 : null);
					RemoveSegmentContent(val7);
					ISFCElement obj6 = lStack.Peek();
					AppendSegment((ISFCBranch)(object)((obj6 is ISFCBranch) ? obj6 : null), val7, i, bLeft: true);
					lStack.Push((ISFCElement)(object)val7);
				}
				else if (sFCTag.TagType == SFCTagType.BranchSegmentEnd)
				{
					lStack.Pop();
				}
			}
			else if (val is ISFCStep)
			{
				object obj7 = ((ICloneable)val).Clone();
				ISFCStep val8 = (ISFCStep)((obj7 is ISFCStep) ? obj7 : null);
				RemoveActionAssociations(val8);
				ISFCElement obj8 = lStack.Peek();
				AppendElement((ISFCSegment)(object)((obj8 is ISFCSegment) ? obj8 : null), (ISFCSegmentElement)(object)val8, i, bLeft: true);
			}
			else if (val is ISFCActionAssociation)
			{
				ISFCElement obj9 = lStack.Peek();
				ISFCElement obj10 = ((obj9 is ISFCSegment) ? obj9 : null);
				Debug.Assert(obj10 != null);
				ISFCSegmentElement element4 = ((ISFCSegment)obj10).GetElement(((ISFCSegment)obj10).ElementCount - 1);
				ISFCStep val9 = (ISFCStep)(object)((element4 is ISFCStep) ? element4 : null);
				Debug.Assert(val9 != null);
				AppendActionAssociation(val9, (ISFCActionAssociation)(object)((val is ISFCActionAssociation) ? val : null), i, bLeft: true);
			}
			else
			{
				object obj11 = ((ICloneable)val).Clone();
				ISFCElement val10 = (ISFCElement)((obj11 is ISFCElement) ? obj11 : null);
				ISFCElement obj12 = lStack.Peek();
				AppendElement((ISFCSegment)(object)((obj12 is ISFCSegment) ? obj12 : null), (ISFCSegmentElement)(object)((val10 is ISFCSegmentElement) ? val10 : null), i, bLeft: true);
			}
		}
		for (int num = lList.Count - 1; num >= 0; num--)
		{
			long num2 = lList[num];
			ISFCItem obj13 = implObj.FindItem(num2);
			ISFCMacro val11 = (ISFCMacro)(object)((obj13 is ISFCMacro) ? obj13 : null);
			ISFCItem obj14 = implObj.FindItem(((ISFCItem)val11).IdParent);
			((ISFCContainer)((obj14 is ISFCSegment) ? obj14 : null)).Remove((ISFCElement)(object)val11);
		}
		SFCCleaner sFCCleaner = new SFCCleaner(null);
		((ISFCElement)implObj.Root).Accept((ISFCElementVisitor)(object)sFCCleaner);
	}
}
