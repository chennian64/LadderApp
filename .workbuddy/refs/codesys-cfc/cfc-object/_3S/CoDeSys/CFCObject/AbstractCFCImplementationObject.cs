#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.LanguageModelUtilities;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

public abstract class AbstractCFCImplementationObject : GenericObject2, ICFCImplementationObject, IImplementationObject, IEmbeddedObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelSnippetProvider, IFindReplace2, IFindReplace, IStructuredLanguageModelSnippetProvider, ICFCRoutingImplementationObject, ISupportRefactoring, IEditorSupportsUpdatePins, ICFCParameterImplementationObject, ISupportLocalization
{
	private CFCItemList _items;

	private LDictionary<long, ICFCItem> _idToItem = new LDictionary<long, ICFCItem>();

	private LDictionary<long, int> _idToExecutionOrder;

	private IObject _ownerObject;

	private IUniqueIdGenerator _idGenerator;

	private long _tempId = 2147483646L;

	private ICFCConnectionPathTable _routingPaths;

	private CFCParameterInitializationMethodObject _parameterMethodGenerator;

	private CFCParameterManager _parameterManager;

	private string _declarationSnippet;

	private string _implementationSnippet;

	private Version _declarationSnippetCompilerVersion;

	private Version _implementationSnippetCompilerVersion;

	private WeakMulticastDelegate _itemAdded;

	private WeakMulticastDelegate _itemRemoved;

	private WeakMulticastDelegate _itemChanged;

	private static bool s_RepairRequired;

	private static IRefactoringHelper RefactoringHelper => APEnvironment.RefactoringService.Helper;

	public ICFCItemList Items => (ICFCItemList)(object)TheItems;

	public IObject OwnerObject
	{
		get
		{
			return _ownerObject;
		}
		set
		{
			_ownerObject = value;
			if (_ownerObject == null)
			{
				return;
			}
			_idGenerator = _ownerObject.UniqueIdGenerator;
			foreach (long key in _idToItem.Keys)
			{
				_idGenerator.Use(key);
			}
		}
	}

	[DefaultSerialization("Items")]
	[StorageVersion("3.3.0.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected CFCItemList TheItems
	{
		get
		{
			return _items;
		}
		set
		{
			//IL_0072: Unknown result type (might be due to invalid IL or missing references)
			//IL_007c: Expected O, but got Unknown
			//IL_0089: Unknown result type (might be due to invalid IL or missing references)
			//IL_0093: Expected O, but got Unknown
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_003b: Expected O, but got Unknown
			//IL_0048: Unknown result type (might be due to invalid IL or missing references)
			//IL_0052: Expected O, but got Unknown
			//IL_00b3: Unknown result type (might be due to invalid IL or missing references)
			//IL_00b9: Expected O, but got Unknown
			//IL_00bc: Unknown result type (might be due to invalid IL or missing references)
			//IL_00c6: Expected O, but got Unknown
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.Owner != null)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_items != null)
			{
				_items.ItemAdded -= new CFCItemEventHandler(HandleItemAdded);
				_items.ItemRemoved -= new CFCItemEventHandler(HandleItemRemoved);
				_items.Owner = null;
			}
			_items = value;
			_items.ItemAdded += new CFCItemEventHandler(HandleItemAdded);
			_items.ItemRemoved += new CFCItemEventHandler(HandleItemRemoved);
			_items.Owner = this;
			foreach (ICFCItem item in _items)
			{
				ICFCItem val = item;
				HandleItemAdded(this, new CFCItemEventArgs(val));
			}
		}
	}

	[DefaultSerialization("ParameterInitializationMethodGenerator")]
	[StorageVersion("3.5.7.0")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected CFCParameterInitializationMethodObject TheParameterInitializationMethodGenerator
	{
		get
		{
			if (_parameterMethodGenerator == null && _parameterManager.GetAllParameters((ParameterOrigin)0).Any())
			{
				_parameterMethodGenerator = new CFCParameterInitializationMethodObject();
			}
			return _parameterMethodGenerator;
		}
		set
		{
			_parameterMethodGenerator = value;
		}
	}

	[DefaultSerialization("RoutingPathTable")]
	[StorageVersion("3.5.3.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected CFCRoutingPathTable TheRoutingPathTable
	{
		get
		{
			return (CFCRoutingPathTable)(object)_routingPaths;
		}
		set
		{
			_routingPaths = (ICFCConnectionPathTable)(object)value;
		}
	}

	public ICFCConnectionPathTable RoutingPaths
	{
		get
		{
			return (ICFCConnectionPathTable)(object)TheRoutingPathTable;
		}
		set
		{
			TheRoutingPathTable = (CFCRoutingPathTable)(object)value;
		}
	}

	public IFCParameterInitializationMethodGenerator ParameterMethodGenerator => (IFCParameterInitializationMethodGenerator)(object)TheParameterInitializationMethodGenerator;

	public ICFCParameterManager ParameterManager => (ICFCParameterManager)(object)_parameterManager;

	public event CFCItemEventHandler ItemAdded
	{
		add
		{
			_itemAdded = WeakMulticastDelegate.CombineUnique(_itemAdded, (Delegate)(object)value);
		}
		remove
		{
			_itemAdded = WeakMulticastDelegate.Remove(_itemAdded, (Delegate)(object)value);
		}
	}

	public event CFCItemEventHandler ItemRemoved
	{
		add
		{
			_itemRemoved = WeakMulticastDelegate.CombineUnique(_itemRemoved, (Delegate)(object)value);
		}
		remove
		{
			_itemRemoved = WeakMulticastDelegate.Remove(_itemRemoved, (Delegate)(object)value);
		}
	}

	public event CFCItemChangedEventHandler ItemChanged
	{
		add
		{
			_itemChanged = WeakMulticastDelegate.CombineUnique(_itemChanged, (Delegate)(object)value);
		}
		remove
		{
			_itemChanged = WeakMulticastDelegate.Remove(_itemChanged, (Delegate)(object)value);
		}
	}

	public AbstractCFCImplementationObject()
	{
		TheItems = new CFCItemList();
		TheRoutingPathTable = new CFCRoutingPathTable();
		_parameterManager = new CFCParameterManager((ICFCImplementationObject)(object)this);
	}

	public override bool Equals(object obj)
	{
		if (!(obj is AbstractCFCImplementationObject abstractCFCImplementationObject))
		{
			return false;
		}
		if (((object)this).GetType() != ((object)abstractCFCImplementationObject).GetType())
		{
			return false;
		}
		IArchiveWriter obj2 = APEnvironment.CreateBinaryArchiveWriter();
		Debug.Assert(obj2 != null);
		ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream();
		obj2.Initialize((Stream)chunkedMemoryStream, Encoding.Unicode);
		obj2.Save((IArchivable)(object)this);
		chunkedMemoryStream.Close();
		byte[] array = chunkedMemoryStream.ToArray();
		IArchiveWriter obj3 = APEnvironment.CreateBinaryArchiveWriter();
		Debug.Assert(obj3 != null);
		ChunkedMemoryStream chunkedMemoryStream2 = new ChunkedMemoryStream();
		obj3.Initialize((Stream)chunkedMemoryStream2, Encoding.Unicode);
		obj3.Save((IArchivable)(object)abstractCFCImplementationObject);
		chunkedMemoryStream2.Close();
		byte[] array2 = chunkedMemoryStream2.ToArray();
		return ArrayHelper.Equals(array, array2);
	}

	public override int GetHashCode()
	{
		return ((object)_items).GetHashCode();
	}

	public ICFCItem Find(long id)
	{
		_idToItem.TryGetValue(id, out var value);
		return value;
	}

	public int GetExecutionOrder(ICFCItem item)
	{
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		if (_idToExecutionOrder == null)
		{
			_idToExecutionOrder = new LDictionary<long, int>();
			FillExecutionOrderTableVisitor visitor = new FillExecutionOrderTableVisitor(_idToExecutionOrder);
			Accept((ICFCItemVisitor)(object)visitor);
		}
		if (!_idToExecutionOrder.TryGetValue(item.Id, out var value))
		{
			return -1;
		}
		return value;
	}

	public void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCImplementationObject)(object)this);
	}

	public abstract string GetPositionText(long position);

	public string GetContentString(ref long position, ref int length, bool word)
	{
		PositionHelper.SplitPosition(position, out var nPositionId, out var nPositionOffset);
		ICFCItem val = Find(nPositionId);
		if (val != null)
		{
			string contentString = val.GetContentString(ref nPositionOffset, ref length, word);
			position = PositionHelper.CombinePosition(nPositionId, nPositionOffset);
			return contentString;
		}
		return null;
	}

	public string GetDeclarationSnippet()
	{
		if (_declarationSnippet == null || _declarationSnippetCompilerVersion != ((ICompilerVersionManager)APEnvironment.CompilerVersionMgr).CompilerVersionToUse())
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			CollectDeclarationSnippetsVisitor collectDeclarationSnippetsVisitor = new CollectDeclarationSnippetsVisitor();
			Accept((ICFCItemVisitor)(object)collectDeclarationSnippetsVisitor);
			foreach (string item in collectDeclarationSnippetsVisitor.Result)
			{
				lStringBuilder.AppendFormat("{0}\r\n", item);
			}
			_declarationSnippet = lStringBuilder.ToString();
			_declarationSnippetCompilerVersion = ((ICompilerVersionManager)APEnvironment.CompilerVersionMgr).CompilerVersionToUse();
			GenerateParamenterInitializationMethod();
		}
		return _declarationSnippet;
	}

	private void GenerateParamenterInitializationMethod()
	{
		if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)7, (ushort)0))
		{
			return;
		}
		IFCParameterInitializationMethodGenerator parameterMethodGenerator = ParameterMethodGenerator;
		if (parameterMethodGenerator is ILanguageModelProvider)
		{
			IMetaObject metaObject = _ownerObject.MetaObject;
			IEnumerable<ICFCParameter2> allParameters = ParameterManager.GetAllParameters((ParameterOrigin)0);
			if (allParameters.Any())
			{
				parameterMethodGenerator.Initialize(Guid.NewGuid(), string.Format(Common.ST_PARAMETERMETHODNAME, metaObject.Name), Common.ST_PARAMETERMETHODRETURNTYPE, allParameters, metaObject);
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).PutLanguageModel((ILanguageModelProvider)(object)((parameterMethodGenerator is ILanguageModelProvider) ? parameterMethodGenerator : null), false);
			}
			else
			{
				((ILanguageModelManager)APEnvironment.LanguageModelMgr).RemoveLanguageModelOfObject(metaObject.ProjectHandle, parameterMethodGenerator.POUGuid);
			}
		}
	}

	public string GetImplementationSnippet()
	{
		if (_implementationSnippet == null || _implementationSnippetCompilerVersion != ((ICompilerVersionManager)APEnvironment.CompilerVersionMgr).CompilerVersionToUse())
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			CollectImplementationSnippetsVisitor collectImplementationSnippetsVisitor = new CollectImplementationSnippetsVisitor();
			Accept((ICFCItemVisitor)(object)collectImplementationSnippetsVisitor);
			foreach (string item in collectImplementationSnippetsVisitor.Result)
			{
				lStringBuilder.AppendFormat("{0}\r\n", item);
			}
			_implementationSnippet = lStringBuilder.ToString();
			_implementationSnippetCompilerVersion = ((ICompilerVersionManager)APEnvironment.CompilerVersionMgr).CompilerVersionToUse();
		}
		return _implementationSnippet;
	}

	public SearchableTextBlock[] GetSearchableTextBlocks()
	{
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is ICFCText);
		Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		LList<SearchableTextBlock> lList = new LList<SearchableTextBlock>();
		foreach (ICFCText item3 in collectItemsVisitor.Result)
		{
			ICFCText val = item3;
			long num = -1L;
			if (val != null && ((ICFCItem)val).OwningList != null && ((ICFCItem)val).OwningList.Owner is ICFCElement)
			{
				num = ((ICFCItem)(ICFCElement)((ICFCItem)val).OwningList.Owner).Id;
			}
			SearchableTextBlock item2 = default(SearchableTextBlock);
			item2.Text = val.Text;
			item2.PositionIds = new long[2]
			{
				num,
				((ICFCItem)val).Id
			};
			item2.PositionOffsets = new int[2];
			lList.Add(item2);
		}
		return lList.ToArray();
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(long nPosition, int nLength)
	{
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Expected O, but got Unknown
		//IL_0081: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor(delegate(ICFCItem item)
		{
			if (!(item is ICFCText))
			{
				return false;
			}
			while (item != null)
			{
				if (item.Id == nPosition)
				{
					return true;
				}
				if (item.OwningList == null)
				{
					break;
				}
				object owner = item.OwningList.Owner;
				item = (ICFCItem)((owner is ICFCItem) ? owner : null);
			}
			return false;
		});
		Accept((ICFCItemVisitor)(object)collectItemsVisitor);
		LList<SearchableTextBlock> lList = new LList<SearchableTextBlock>();
		foreach (ICFCText item3 in collectItemsVisitor.Result)
		{
			ICFCText val = item3;
			long num = -1L;
			if (val != null && ((ICFCItem)val).OwningList != null && ((ICFCItem)val).OwningList.Owner is ICFCElement)
			{
				num = ((ICFCItem)(ICFCElement)((ICFCItem)val).OwningList.Owner).Id;
			}
			SearchableTextBlock item2 = default(SearchableTextBlock);
			item2.Text = val.Text;
			item2.PositionIds = new long[2]
			{
				num,
				((ICFCItem)val).Id
			};
			item2.PositionOffsets = new int[2];
			lList.Add(item2);
		}
		return lList.ToArray();
	}

	public void Replace(long position, int length, string replacement)
	{
		PositionHelper.SplitPosition(position, out var nPositionId, out var nPositionOffset);
		ICFCItem val = Find(nPositionId);
		if (val != null && val is ICFCText)
		{
			ReplaceText((ICFCText)(object)((val is ICFCText) ? val : null), replacement, nPositionOffset, length);
		}
	}

	private void ReplaceText(ICFCText oldText, string stReplacement, short nPositionOffset, int length)
	{
		if (oldText == null)
		{
			throw new ArgumentNullException("oldText");
		}
		string text = oldText.Text;
		text = text.Remove(nPositionOffset, length);
		text = text.Insert(nPositionOffset, stReplacement);
		oldText.Text = text;
	}

	protected virtual void OnItemAdded(CFCItemEventArgs e)
	{
		if (_itemAdded != null)
		{
			_itemAdded.Invoke(this, e);
		}
	}

	protected virtual void OnItemRemoved(CFCItemEventArgs e)
	{
		if (_itemRemoved != null)
		{
			_itemRemoved.Invoke(this, e);
		}
	}

	protected virtual void OnItemChanged(CFCItemChangedEventArgs e)
	{
		if (_itemChanged != null)
		{
			_itemChanged.Invoke(this, e);
		}
	}

	protected string GetPositionTextForItem(long position, out ICFCItem item)
	{
		PositionHelper.SplitPosition(position, out var nPositionId, out var _);
		item = Find(nPositionId);
		if (item is ICFCText && item.OwningList != null)
		{
			object owner = item.OwningList.Owner;
			item = (ICFCItem)((owner is ICFCItem) ? owner : null);
		}
		if (item is CFCInputElement)
		{
			try
			{
				ICFCItem obj = item;
				IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections((ICFCImplementationObject)(object)this, (ICFCElement)(object)((obj is ICFCElement) ? obj : null));
				if (associatedConnections == null || associatedConnections.Count < 1)
				{
					return string.Format(Strings.InputElement);
				}
				ICFCItem val = Find(associatedConnections[0].DestinationPinId);
				while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
				{
					object owner2 = val.OwningList.Owner;
					val = (ICFCItem)((owner2 is ICFCItem) ? owner2 : null);
				}
				if (val != null)
				{
					item = val;
				}
			}
			catch (Exception)
			{
			}
		}
		while (item != null)
		{
			int executionOrder = GetExecutionOrder(item);
			if (executionOrder >= 0)
			{
				return string.Format(Strings.ElementPosition, executionOrder);
			}
			if (item is CFCSourceConnectionMark)
			{
				return string.Format(Strings.ConnectionMarkPosition, ((CFCSourceConnectionMark)(object)item).Name);
			}
			if (item is CFCSinkConnectionMark)
			{
				return string.Format(Strings.ConnectionMarkPosition, ((CFCSinkConnectionMark)(object)item).Name);
			}
			if (item.OwningList == null)
			{
				break;
			}
			object owner3 = item.OwningList.Owner;
			item = (ICFCItem)((owner3 is ICFCItem) ? owner3 : null);
		}
		return null;
	}

	private void HandleItemAdded(object sender, CFCItemEventArgs e)
	{
		AddIds(e.Item);
		AttachToEvents(e.Item);
		_idToExecutionOrder = null;
		_declarationSnippet = null;
		_implementationSnippet = null;
		OnItemAdded(e);
	}

	private void HandleItemRemoved(object sender, CFCItemEventArgs e)
	{
		OnItemRemoved(e);
		_declarationSnippet = null;
		_implementationSnippet = null;
		_idToExecutionOrder = null;
		DetachFromEvents(e.Item);
		RemoveIds(e.Item);
	}

	private void HandleItemChanged(object sender, CFCItemChangedEventArgs e)
	{
		_idToExecutionOrder = null;
		_declarationSnippet = null;
		_implementationSnippet = null;
		OnItemChanged(e);
	}

	private void AddIds(ICFCItem item)
	{
		Debug.Assert(item != null);
		AddRemoveIdsVisitor addRemoveIdsVisitor = new AddRemoveIdsVisitor(_idToItem, _idGenerator, _tempId, add: true);
		item.Accept((ICFCItemVisitor)(object)addRemoveIdsVisitor);
		_tempId = addRemoveIdsVisitor.TempId;
	}

	private void RemoveIds(ICFCItem item)
	{
		Debug.Assert(item != null);
		AddRemoveIdsVisitor addRemoveIdsVisitor = new AddRemoveIdsVisitor(_idToItem, _idGenerator, _tempId, add: false);
		item.Accept((ICFCItemVisitor)(object)addRemoveIdsVisitor);
		_tempId = addRemoveIdsVisitor.TempId;
	}

	private void AttachToEvents(ICFCItem item)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Expected O, but got Unknown
		//IL_0033: Expected O, but got Unknown
		//IL_0033: Expected O, but got Unknown
		Debug.Assert(item != null);
		AttachDetachEventsVisitor attachDetachEventsVisitor = new AttachDetachEventsVisitor(new CFCItemChangedEventHandler(HandleItemChanged), new CFCItemEventHandler(HandleItemAdded), new CFCItemEventHandler(HandleItemRemoved), attach: true);
		item.Accept((ICFCItemVisitor)(object)attachDetachEventsVisitor);
	}

	private void DetachFromEvents(ICFCItem item)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Expected O, but got Unknown
		//IL_0033: Expected O, but got Unknown
		//IL_0033: Expected O, but got Unknown
		Debug.Assert(item != null);
		AttachDetachEventsVisitor attachDetachEventsVisitor = new AttachDetachEventsVisitor(new CFCItemChangedEventHandler(HandleItemChanged), new CFCItemEventHandler(HandleItemAdded), new CFCItemEventHandler(HandleItemRemoved), attach: false);
		item.Accept((ICFCItemVisitor)(object)attachDetachEventsVisitor);
	}

	public ISequenceStatement GetStructuredDeclarationSnippet(ILanguageModelBuilder builder, out Operator kind, out string name)
	{
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Expected O, but got Unknown
		if (builder == null)
		{
			throw new ArgumentNullException("builder");
		}
		kind = (Operator)0;
		name = string.Empty;
		if (!(builder is ILanguageModelBuilder5))
		{
			return null;
		}
		CollectStructuredDeclarationSnippetsVisitor collectStructuredDeclarationSnippetsVisitor = new CollectStructuredDeclarationSnippetsVisitor((ILanguageModelBuilder5)builder);
		Accept((ICFCItemVisitor)(object)collectStructuredDeclarationSnippetsVisitor);
		GenerateParamenterInitializationMethod();
		return collectStructuredDeclarationSnippetsVisitor.Result;
	}

	public ISequenceStatement GetStructuredImplementationSnippet(ILanguageModelBuilder builder)
	{
		ILanguageModelBuilder5 val = (ILanguageModelBuilder5)(object)((builder is ILanguageModelBuilder5) ? builder : null);
		if (val == null)
		{
			return null;
		}
		CollectStructuredImplementationSnippetsVisitor collectStructuredImplementationSnippetsVisitor = new CollectStructuredImplementationSnippetsVisitor(val);
		Accept((ICFCItemVisitor)(object)collectStructuredImplementationSnippetsVisitor);
		return collectStructuredImplementationSnippetsVisitor.Result;
	}

	public bool Supports(Type operation)
	{
		if (typeof(IRefactoringRenameOperation).IsAssignableFrom(operation) || typeof(IRefactoringAddVariableOperation).IsAssignableFrom(operation) || typeof(IRefactoringRemoveVariableOperation).IsAssignableFrom(operation) || typeof(IRefactoringReorderVariablesOperation).IsAssignableFrom(operation))
		{
			return true;
		}
		return false;
	}

	public bool Perform(RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences)
	{
		//IL_008f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Expected O, but got Unknown
		//IL_00da: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e4: Expected O, but got Unknown
		//IL_0122: Unknown result type (might be due to invalid IL or missing references)
		//IL_012c: Expected O, but got Unknown
		//IL_016a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0174: Expected O, but got Unknown
		IDictionary<long, ICrossRefCollection> dictionary = null;
		bool flag = false;
		IEnumerable<ICrossReferenceNode> enumerable = ((IEnumerable<ICrossReferenceNode>)crossReferences).Where((ICrossReferenceNode p) => crossReferences[p] is IRefactoringRenameOperation);
		IEnumerable<ICrossReferenceNode> enumerable2 = ((IEnumerable<ICrossReferenceNode>)crossReferences).Where((ICrossReferenceNode p) => crossReferences[p] is IRefactoringAddVariableOperation);
		IEnumerable<ICrossReferenceNode> enumerable3 = ((IEnumerable<ICrossReferenceNode>)crossReferences).Where((ICrossReferenceNode p) => crossReferences[p] is IRefactoringRemoveVariableOperation);
		IEnumerable<ICrossReferenceNode> enumerable4 = ((IEnumerable<ICrossReferenceNode>)crossReferences).Where((ICrossReferenceNode p) => crossReferences[p] is IRefactoringReorderVariablesOperation);
		if (enumerable.Any())
		{
			IRefactoringHelper refactoringHelper = RefactoringHelper;
			ICrossRefCollection obj = crossReferences;
			dictionary = refactoringHelper.CreateCrossRefCollection(enumerable, new CrossRefNodeMapper(obj.GetOperationFor)).SplitByPositionId();
			if (dictionary != null)
			{
				RefactoringRenameVisitor refactoringRenameVisitor = new RefactoringRenameVisitor(dictionary, (ICFCImplementationObject)(object)this);
				Accept((ICFCItemVisitor)(object)refactoringRenameVisitor);
				flag |= refactoringRenameVisitor.Modified;
			}
		}
		if (enumerable2.Any())
		{
			IRefactoringHelper refactoringHelper2 = RefactoringHelper;
			ICrossRefCollection obj2 = crossReferences;
			dictionary = refactoringHelper2.CreateCrossRefCollection(enumerable2, new CrossRefNodeMapper(obj2.GetOperationFor)).SplitByPositionId();
			RefactoringAddVariableVisitor refactoringAddVariableVisitor = new RefactoringAddVariableVisitor(dictionary, (ICFCImplementationObject)(object)this);
			Accept((ICFCItemVisitor)(object)refactoringAddVariableVisitor);
			flag |= refactoringAddVariableVisitor.Modified;
		}
		if (enumerable3.Any())
		{
			IRefactoringHelper refactoringHelper3 = RefactoringHelper;
			ICrossRefCollection obj3 = crossReferences;
			dictionary = refactoringHelper3.CreateCrossRefCollection(enumerable3, new CrossRefNodeMapper(obj3.GetOperationFor)).SplitByPositionId();
			RefactoringRemoveVariableVisitor refactoringRemoveVariableVisitor = new RefactoringRemoveVariableVisitor(dictionary, (ICFCImplementationObject)(object)this);
			Accept((ICFCItemVisitor)(object)refactoringRemoveVariableVisitor);
			flag |= refactoringRemoveVariableVisitor.Modified;
		}
		if (enumerable4.Any())
		{
			IRefactoringHelper refactoringHelper4 = RefactoringHelper;
			ICrossRefCollection obj4 = crossReferences;
			dictionary = refactoringHelper4.CreateCrossRefCollection(enumerable4, new CrossRefNodeMapper(obj4.GetOperationFor)).SplitByPositionId();
			RefactoringReorderVariablesVisitor refactoringReorderVariablesVisitor = new RefactoringReorderVariablesVisitor(dictionary, (ICFCImplementationObject)(object)this);
			Accept((ICFCItemVisitor)(object)refactoringReorderVariablesVisitor);
			flag |= refactoringReorderVariablesVisitor.Modified;
		}
		return flag;
	}

	public IList<ILocalizableText> GetLocalizableTexts(LocalizationEventArgs args)
	{
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Expected O, but got Unknown
		//IL_00d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0194: Unknown result type (might be due to invalid IL or missing references)
		//IL_019b: Invalid comparison between Unknown and I4
		//IL_010b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0110: Unknown result type (might be due to invalid IL or missing references)
		//IL_0112: Unknown result type (might be due to invalid IL or missing references)
		//IL_0116: Invalid comparison between Unknown and I4
		//IL_0126: Unknown result type (might be due to invalid IL or missing references)
		//IL_012a: Invalid comparison between Unknown and I4
		//IL_0118: Unknown result type (might be due to invalid IL or missing references)
		//IL_011c: Invalid comparison between Unknown and I4
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		//IL_012c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0130: Invalid comparison between Unknown and I4
		//IL_011e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0122: Invalid comparison between Unknown and I4
		//IL_013a: Unknown result type (might be due to invalid IL or missing references)
		LList<ILocalizableText> lList = new LList<ILocalizableText>();
		if (APEnvironment.LocalizationManagerOrNull != null)
		{
			CollectItemsVisitor collectItemsVisitor = new CollectItemsVisitor((ICFCItem item) => item is ICFCText);
			Accept((ICFCItemVisitor)(object)collectItemsVisitor);
			IToken val5 = default(IToken);
			foreach (ICFCText item in collectItemsVisitor.Result)
			{
				ICFCText val = item;
				ICFCElement val2 = (ICFCElement)((((ICFCItem)val).OwningList != null && ((ICFCItem)val).OwningList.Owner != null) ? /*isinst with value type is only supported in some contexts*/: null);
				if (val2 == null)
				{
					continue;
				}
				ILocalizableText val3 = null;
				if (val2 is CFCCommentElement)
				{
					val3 = Common.TranslationHelper.CreateText(args.Content, (LocalizationContent)8, val.Text);
					Common.TranslationHelper.AddToResultWithPositionCheck(args, OwnerObject.MetaObject.ObjectGuid, val3, 1, (IList<ILocalizableText>)lList);
				}
				else if (((Enum)args.Content).HasFlag((Enum)(object)(LocalizationContent)6))
				{
					for (IScanner val4 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(val.Text, false, false, false, false); (int)val4.GetNext(ref val5) != 21; Common.TranslationHelper.AddToResultWithPositionCheck(args, OwnerObject.MetaObject.ObjectGuid, val3, 1, (IList<ILocalizableText>)lList), val3 = null)
					{
						TokenType type = val5.Type;
						if ((int)type <= 13)
						{
							if ((int)type != 9)
							{
								if ((int)type == 13)
								{
									val3 = Common.TranslationHelper.CreateText(args.Content, (LocalizationContent)2, val4.GetTokenText(val5));
								}
								continue;
							}
						}
						else if ((int)type != 17 && (int)type != 22)
						{
							continue;
						}
						val3 = Common.TranslationHelper.CreateText(args.Content, (LocalizationContent)4, val4.GetTokenText(val5));
					}
				}
				val3 = null;
			}
		}
		return lList;
	}
}
