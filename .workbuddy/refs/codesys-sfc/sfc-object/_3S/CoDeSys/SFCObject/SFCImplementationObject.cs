#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.WorkspaceObject;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{74F81948-1328-492c-B6C1-A9EA72048B28}")]
[StorageVersion("3.3.0.0")]
public class SFCImplementationObject : GenericObject2, ISFCImplementationObject2, ISFCImplementationObject, IImplementationObject, IEmbeddedObject, IGenericObject, IArchivable, ICloneable, IComparable, ILanguageModelSnippetProvider, IRequiresState, IFindReplace2, IFindReplace, ISupportRefactoring, ISupportLocalization
{
	private static readonly Lazy<IRefactoringHelper3> s_refactoringHelper3;

	private SFCSegment _root;

	private LDictionary<long, ISFCItem> _idToItem = new LDictionary<long, ISFCItem>();

	private LDictionaryCI<IList> _branchLabels;

	private IUniqueIdGenerator _idGenerator;

	private IObject _ownerObject;

	private string _stDeclarationSnippet;

	private string _stErrorSnippet;

	private string _stWarningSnippet;

	private ISFCImplementationObject _sfcImplObjCorrected;

	private static readonly string POSITION;

	private static LDictionary<Guid, IMetaObject> s_MetaObjects;

	[DefaultSerialization("Categories")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private LDictionary<Guid, ISFCAttributeCategory> _categories = new LDictionary<Guid, ISFCAttributeCategory>();

	[DefaultSerialization("Attributes")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private LDictionary<Guid, ISFCAttributeDescription> _attributes = new LDictionary<Guid, ISFCAttributeDescription>();

	[DefaultSerialization("EnumTemplates")]
	[StorageVersion("3.3.0.0")]
	[StorageSaveAsNonGenericCollection("3.3.0.0-3.5.0.255")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private LDictionary<Guid, IEnumValueTemplate> _enumTemplates = new LDictionary<Guid, IEnumValueTemplate>();

	private static IOptionKey s_projectOptionsKey;

	private WeakMulticastDelegate _ehElementAdded;

	private WeakMulticastDelegate _ehElementRemoved;

	private WeakMulticastDelegate _ehItemIdChanged;

	private WeakMulticastDelegate _ehAttributeValueChanged;

	private static IRefactoringHelper3 RefactoringHelper3 => s_refactoringHelper3.Value;

	public ISFCSegment Root => (ISFCSegment)(object)TheRoot;

	[DefaultSerialization("Root")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private SFCSegment TheRoot
	{
		get
		{
			return _root;
		}
		set
		{
			//IL_0045: Unknown result type (might be due to invalid IL or missing references)
			//IL_004f: Expected O, but got Unknown
			if (value == null)
			{
				throw new ArgumentNullException();
			}
			if (value.IdParent != value.IDVOID)
			{
				throw new ArgumentException("The list is already owned by another object.");
			}
			if (_root != null)
			{
				DetachFromEvents((ISFCElement)(object)_root);
			}
			_root = value;
			HandleElementAdded(this, new SFCElementEventArgs((ISFCElement)(object)_root));
		}
	}

	private ISFCSegment RootAlternative
	{
		get
		{
			if (_sfcImplObjCorrected != null)
			{
				return _sfcImplObjCorrected.Root;
			}
			return Root;
		}
	}

	private ISFCImplementationObject ThisAlternative
	{
		get
		{
			if (_sfcImplObjCorrected == null)
			{
				return (ISFCImplementationObject)(object)this;
			}
			return _sfcImplObjCorrected;
		}
	}

	public long IDVOID => new SFCItem().IDVOID;

	public IObject OwnerObject
	{
		get
		{
			return _ownerObject;
		}
		set
		{
			_ownerObject = value;
			if (_ownerObject != null)
			{
				_idGenerator = _ownerObject.UniqueIdGenerator;
				SFCIdProcessor sFCIdProcessor = new SFCIdProcessor((ISFCImplementationObject)(object)this, _idGenerator, SFCIdProcessorMode.InitIdGenerator);
				((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCIdProcessor);
				SFCIdProcessor sFCIdProcessor2 = new SFCIdProcessor((ISFCImplementationObject)(object)this, _idGenerator, SFCIdProcessorMode.AddIds);
				((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCIdProcessor2);
			}
		}
	}

	public bool IsPOUImplementation
	{
		get
		{
			if (typeof(IPOUObject).IsAssignableFrom(((object)_ownerObject).GetType()))
			{
				return true;
			}
			return false;
		}
	}

	public bool CalcActiveTransOnly => GetSFCProperty()?.CalcActiveTransOnly ?? false;

	private LDictionary<long, ISFCItem> AllItems => _idToItem;

	public event SFCElementEventHandler ElementAdded
	{
		add
		{
			_ehElementAdded = WeakMulticastDelegate.CombineUnique(_ehElementAdded, (Delegate)(object)value);
		}
		remove
		{
			_ehElementAdded = WeakMulticastDelegate.Remove(_ehElementAdded, (Delegate)(object)value);
		}
	}

	public event SFCElementEventHandler ElementRemoved
	{
		add
		{
			_ehElementRemoved = WeakMulticastDelegate.CombineUnique(_ehElementRemoved, (Delegate)(object)value);
		}
		remove
		{
			_ehElementRemoved = WeakMulticastDelegate.Remove(_ehElementRemoved, (Delegate)(object)value);
		}
	}

	public event SFCItemIdChangedEventHandler ItemIdChanged
	{
		add
		{
			_ehItemIdChanged = WeakMulticastDelegate.CombineUnique(_ehItemIdChanged, (Delegate)(object)value);
		}
		remove
		{
			_ehItemIdChanged = WeakMulticastDelegate.Remove(_ehItemIdChanged, (Delegate)(object)value);
		}
	}

	public event SFCAttributeValueChangedEventHandler AttributeValueChanged
	{
		add
		{
			_ehAttributeValueChanged = WeakMulticastDelegate.CombineUnique(_ehAttributeValueChanged, (Delegate)(object)value);
		}
		remove
		{
			_ehAttributeValueChanged = WeakMulticastDelegate.Remove(_ehAttributeValueChanged, (Delegate)(object)value);
		}
	}

	public SFCImplementationObject()
	{
		TheRoot = new SFCSegment();
	}

	static SFCImplementationObject()
	{
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Expected O, but got Unknown
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Expected O, but got Unknown
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Expected O, but got Unknown
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b1: Expected O, but got Unknown
		s_refactoringHelper3 = new Lazy<IRefactoringHelper3>(delegate
		{
			IRefactoringHelper helper = APEnvironment.RefactoringService.Helper;
			return (IRefactoringHelper3)(object)((helper is IRefactoringHelper3) ? helper : null);
		});
		POSITION = Strings.GetString("Position");
		s_MetaObjects = new LDictionary<Guid, IMetaObject>();
		s_projectOptionsKey = null;
		APEnvironment.ObjectMgr.ObjectAdded += new ObjectEventHandler(OnObjectAdded);
		APEnvironment.ObjectMgr.ObjectAdding += new ObjectAddingEventHandler(OnObjectAdding);
		APEnvironment.ObjectMgr.ObjectModified += new ObjectModifiedEventHandler(OnObjectModified);
		APEnvironment.ObjectMgr.ProjectClosed += new ProjectClosedEventHandler(OnProjectClosed);
		IObjectManager objectMgr = APEnvironment.ObjectMgr;
		ISVInterceptionProvider val = (ISVInterceptionProvider)(object)((objectMgr is ISVInterceptionProvider) ? objectMgr : null);
		if (val != null)
		{
			val.SVNodesPastingInterception += new SVNodesPastingInterceptionHandler(OnSVNodesPastingInterception);
		}
	}

	public override void AfterClone()
	{
		((GenericObject)this).AfterClone();
		_idToItem.Clear();
		SFCHashProcessor sfcvisitor = new SFCHashProcessor(this, bRemove: false);
		_root.Accept((ISFCElementVisitor)(object)sfcvisitor);
	}

	public override void AfterDeserialize()
	{
		((GenericObject)this).AfterDeserialize();
		_idToItem.Clear();
		SFCHashProcessor sfcvisitor = new SFCHashProcessor(this, bRemove: false);
		_root.Accept((ISFCElementVisitor)(object)sfcvisitor);
		AddCategoriesAndAttributes();
		IGenericValueFactory val = APEnvironment.CreateGenericValueFactory();
		foreach (IEnumValueTemplate value in _enumTemplates.Values)
		{
			val.AddEnumValueTemplate(value);
		}
	}

	public ISFCItem FindItem(long nId)
	{
		if (_idToItem.TryGetValue(nId, out var value))
		{
			return value;
		}
		return null;
	}

	public string GetElementPath(ISFCElement element, string stPath, string stDevider)
	{
		if (((ISFCItem)element).IdParent != IDVOID)
		{
			for (ISFCElement element2 = GetElement(FindItem(((ISFCItem)element).IdParent)); element2 != null; element2 = GetElement(FindItem(((ISFCItem)element2).IdParent)))
			{
				ISFCMacro val = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
				if (val != null)
				{
					if (stPath != string.Empty)
					{
						stPath = stPath.Insert(0, stDevider);
					}
					stPath = stPath.Insert(0, ((ISFCElement)val).Name.Value.Value);
					return GetElementPath((ISFCElement)(object)val, stPath, stDevider);
				}
			}
		}
		return stPath;
	}

	public void RemoveItem(long nId)
	{
		_idToItem.Remove(nId);
	}

	public void AddItem(ISFCItem item)
	{
		if (item.Id != item.IDVOID)
		{
			_idToItem[item.Id] = item;
		}
	}

	public ISFCElement GetElement(ISFCItem item)
	{
		if (item == null)
		{
			return null;
		}
		if (item.Element != null)
		{
			return item.Element;
		}
		Debug.Assert(item.IdParent != item.Id);
		return GetElement(FindItem(item.IdParent));
	}

	public ISFCElement GetElement(long id)
	{
		return GetElement(FindItem(id));
	}

	public string GetPositionText(long nPosition)
	{
		if (nPosition != IDVOID)
		{
			PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
			ISFCItem val = FindItem(nPositionId);
			if (val != null)
			{
				ISFCElement element = GetElement(val);
				if (element != null)
				{
					string text = string.Empty;
					if (val is ISFCAttribute)
					{
						text = GetAttributeDescription(((ISFCAttribute)((val is ISFCAttribute) ? val : null)).AttributeId).Title;
					}
					string text2 = GetElementPath(element, "", ".");
					if (text2.Length > 0)
					{
						text2 += ".";
					}
					text2 += element.Name.Value.Value;
					string text3 = new SFCElementFactory().GetElementClassName(element);
					if (element is ISFCActionAssociation)
					{
						ISFCActionAssociation val2 = (ISFCActionAssociation)(object)((element is ISFCActionAssociation) ? element : null);
						ISFCElement element2 = GetElement(((ISFCItem)val2).IdParent);
						ISFCStep val3 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
						if (val3 != null)
						{
							text2 = text2 + " / " + ((ISFCElement)val3).Name.Value.Value;
						}
					}
					if (element is ISFCStep && text != string.Empty)
					{
						text3 = text;
					}
					if (text3 != null)
					{
						return $"{text3} {text2}";
					}
				}
			}
		}
		return null;
	}

	public ISFCAttributeCategory GetCategory(Guid guidCategory)
	{
		if (_categories.TryGetValue(guidCategory, out var value))
		{
			return value;
		}
		return null;
	}

	public ISFCAttributeDescription GetAttributeDescription(Guid attribute)
	{
		if (_attributes.TryGetValue(attribute, out var value))
		{
			return value;
		}
		return null;
	}

	public ISFCAttributeCategory AddCategory(ISFCAttributeCategory category)
	{
		Debug.Assert(category.Id != Guid.Empty);
		_categories[category.Id] = category;
		return category;
	}

	public ISFCAttributeDescription AddAttribute(ISFCAttributeDescription attribute)
	{
		Debug.Assert(attribute.Id != Guid.Empty);
		_attributes[attribute.Id] = attribute;
		return attribute;
	}

	public string GetContentString(ref long nPosition, ref int nLength, bool bWord)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ISFCItem val = FindItem(nPositionId);
		if (val != null)
		{
			string contentString = val.GetContentString(ref nPositionOffset, ref nLength, bWord);
			nPosition = PositionHelper.CombinePosition(nPositionId, nPositionOffset);
			return contentString;
		}
		return null;
	}

	public string GetDeclarationSnippet()
	{
		if (_stDeclarationSnippet != null)
		{
			string stDeclarationSnippet = _stDeclarationSnippet;
			_stDeclarationSnippet = null;
			return stDeclarationSnippet;
		}
		GetErrorsAndWarnings();
		string stNamespace = null;
		SFCProperty sFCProperty = GetSFCProperty();
		if (sFCProperty != null)
		{
			stNamespace = sFCProperty.LibNamespace;
		}
		string text;
		if (_stErrorSnippet.Length == 0)
		{
			SFCTransitionVars sFCTransitionVars = new SFCTransitionVars();
			((ISFCElement)RootAlternative).Accept((ISFCElementVisitor)(object)sFCTransitionVars);
			_stErrorSnippet = sFCTransitionVars.ErrorSnippet;
			if (_stErrorSnippet.Length == 0)
			{
				SFCDeclarationsCollector sFCDeclarationsCollector = new SFCDeclarationsCollector(ThisAlternative, stNamespace, sFCProperty);
				((ISFCElement)RootAlternative).Accept((ISFCElementVisitor)(object)sFCDeclarationsCollector);
				text = sFCDeclarationsCollector.Declarations;
				_branchLabels = sFCDeclarationsCollector.BranchLabels;
			}
			else
			{
				text = new SFCDeclarationsCollector(ThisAlternative, stNamespace, sFCProperty).FlagDeclarations;
				_branchLabels = null;
			}
		}
		else
		{
			text = new SFCDeclarationsCollector(ThisAlternative, stNamespace, sFCProperty).FlagDeclarations;
			text += SFCSurrogateImplementationsCollector.SurrogateDeclaration;
			_branchLabels = null;
		}
		_stDeclarationSnippet = text;
		return text;
	}

	public string GetImplementationSnippet()
	{
		if (_stDeclarationSnippet == null)
		{
			GetDeclarationSnippet();
		}
		else
		{
			_stDeclarationSnippet = null;
		}
		LStringBuilder lStringBuilder = new LStringBuilder(_stWarningSnippet);
		lStringBuilder.Append("{nobp}\r\n");
		if (_stErrorSnippet.Length == 0)
		{
			string stNamespace = null;
			SFCProperty sFCProperty = GetSFCProperty();
			if (sFCProperty != null)
			{
				stNamespace = sFCProperty.LibNamespace;
			}
			string stPOU = null;
			IMetaObjectStub pOUObject = GetPOUObject();
			if (pOUObject != null)
			{
				stPOU = pOUObject.Name;
			}
			SFCImplementationsCollector sFCImplementationsCollector = new SFCImplementationsCollector(_branchLabels, stNamespace, stPOU, sFCProperty, pOUObject, OwnerObject);
			((ISFCElement)RootAlternative).Accept((ISFCElementVisitor)(object)sFCImplementationsCollector);
			lStringBuilder.Append(sFCImplementationsCollector.Implementations);
		}
		else
		{
			lStringBuilder.Append(_stErrorSnippet);
			SFCSurrogateImplementationsCollector sFCSurrogateImplementationsCollector = new SFCSurrogateImplementationsCollector();
			((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCSurrogateImplementationsCollector);
			lStringBuilder.Append(sFCSurrogateImplementationsCollector.SurrogateImplementation);
		}
		lStringBuilder.Append("{bp}\r\n");
		return lStringBuilder.ToString();
	}

	public void AddCategoriesAndAttributes()
	{
		foreach (ISFCAttributeFactory sFCAttributeFactory in APEnvironment.SFCAttributeFactories)
		{
			ISFCAttributeCategory[] array = sFCAttributeFactory.CreateCategories();
			if (array != null)
			{
				ISFCAttributeCategory[] array2 = array;
				foreach (ISFCAttributeCategory val in array2)
				{
					Debug.Assert(val is SFCAttributeCategory);
					ISFCAttributeCategory val2 = AddCategory(val);
					if (val2 != null && val2.Factory == Guid.Empty)
					{
						val2.Factory = SFCImplementationObjectFactory.TypeGuid(((object)sFCAttributeFactory).GetType());
					}
				}
			}
			ISFCAttributeDescription[] array3 = sFCAttributeFactory.CreateAttributeDescriptions();
			if (array3 == null)
			{
				continue;
			}
			ISFCAttributeDescription[] array4 = array3;
			foreach (ISFCAttributeDescription obj in array4)
			{
				Debug.Assert(obj is SFCAttributeDescription);
				ISFCAttributeDescription val3 = obj;
				if (val3 != null)
				{
					val3.Factory = SFCImplementationObjectFactory.TypeGuid(((object)sFCAttributeFactory).GetType());
				}
				AddAttribute(val3);
			}
		}
	}

	public SearchableTextBlock[] GetSearchableTextBlocks()
	{
		SFCTextsCollector sFCTextsCollector = new SFCTextsCollector((ISFCImplementationObject)(object)this);
		((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCTextsCollector);
		SearchableTextBlock[] textBlocks = sFCTextsCollector.TextBlocks;
		Debug.Assert(textBlocks != null);
		return textBlocks;
	}

	public void Replace(long nPosition, int nLength, string stReplacement)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ISFCItem obj = FindItem(nPositionId);
		ISFCAttribute val = (ISFCAttribute)(object)((obj is ISFCAttribute) ? obj : null);
		if (val != null)
		{
			string value = val.Value.Value;
			if (!string.IsNullOrEmpty(value))
			{
				value = value.Remove(nPositionOffset, nLength);
				value = value.Insert(nPositionOffset, stReplacement);
				val.Value.Value = value;
			}
		}
	}

	private static void OnObjectAdded(object sender, ObjectEventArgs e)
	{
		int projectHandle = e.ProjectHandle;
		Guid objectGuid = e.ObjectGuid;
		if (s_MetaObjects.ContainsKey(objectGuid))
		{
			return;
		}
		IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, objectGuid);
		Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
		bool flag = false;
		Type[] array = embeddedObjectTypes;
		foreach (Type c in array)
		{
			if (typeof(ISFCImplementationObject2).IsAssignableFrom(c))
			{
				flag = true;
				break;
			}
		}
		if (!flag)
		{
			return;
		}
		SFCProperty sFCProperty = metaObjectStub.GetProperty(SFCProperty.Guid) as SFCProperty;
		if (sFCProperty != null)
		{
			return;
		}
		IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(projectHandle, objectGuid);
		if (objectToModify == null)
		{
			return;
		}
		try
		{
			s_MetaObjects.Add(objectGuid, objectToModify);
			sFCProperty = new SFCProperty();
			sFCProperty.SetToCurrentDefaults();
			sFCProperty.UseDefaults = true;
			objectToModify.AddProperty((IObjectProperty)(object)sFCProperty);
		}
		finally
		{
			APEnvironment.ObjectMgr.SetObject(objectToModify, true, (object)null);
			s_MetaObjects.Remove(objectGuid);
		}
	}

	private static void OnObjectAdding(object sender, ObjectAddingEventArgs e)
	{
		if (!(e is ObjectAddingEventArgs2) || ((ObjectAddingEventArgs2)((e is ObjectAddingEventArgs2) ? e : null)).PastedObject != null)
		{
			return;
		}
		((object)e.Object).GetType();
		if (!typeof(IActionObject).IsAssignableFrom(((object)e.Object).GetType()) || e.Object.EmbeddedObjects.Length == 0 || !typeof(ISFCImplementationObject).IsAssignableFrom(((object)e.Object.EmbeddedObjects[0]).GetType()))
		{
			return;
		}
		IEmbeddedObject obj = e.Object.EmbeddedObjects[0];
		ISFCImplementationObject val = (ISFCImplementationObject)(object)((obj is ISFCImplementationObject) ? obj : null);
		if (val.Root.ElementCount == 3)
		{
			ISFCSegmentElement element = val.Root.GetElement(0);
			ISFCStep val2 = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			ISFCSegmentElement element2 = val.Root.GetElement(2);
			ISFCJump val3 = (ISFCJump)(object)((element2 is ISFCJump) ? element2 : null);
			if (val2 != null && val3 != null && ((ISFCElement)val2).Name.Value.Value == "Init" && ((ISFCElement)val3).Name.Value.Value == "Init")
			{
				((ISFCElement)val2).Name.Value.Value = "Init_" + e.Name;
				((ISFCElement)val3).Name.Value.Value = "Init_" + e.Name;
			}
		}
	}

	private static void OnObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		if (s_projectOptionsKey != null)
		{
			return;
		}
		IOptionKey rootKey = APEnvironment.OptionStorage.GetRootKey((OptionRoot)0);
		if (rootKey.HasSubKey(OptionsHelper.SUB_KEY))
		{
			s_projectOptionsKey = rootKey.OpenSubKey(OptionsHelper.SUB_KEY);
			return;
		}
		IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(e.ProjectHandle, e.ObjectGuid);
		if (metaObjectStub == null)
		{
			return;
		}
		Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
		if (embeddedObjectTypes == null)
		{
			return;
		}
		for (int num = embeddedObjectTypes.Length - 1; num >= 0; num--)
		{
			if (typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[num]))
			{
				IOptionKey val = APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).OpenSubKey(OptionsHelper.SUB_KEY);
				if (val != null)
				{
					s_projectOptionsKey = APEnvironment.OptionStorage.GetRootKey((OptionRoot)0).CreateSubKey(OptionsHelper.SUB_KEY);
					string[] valueNames = val.ValueNames;
					foreach (string text in valueNames)
					{
						s_projectOptionsKey[text] = val[text];
					}
					if (val.HasValue(OptionsHelper.LIBRARY_TITLE, typeof(string)))
					{
						s_projectOptionsKey[OptionsHelper.LIBRARY_TITLE] = (string)val[OptionsHelper.LIBRARY_TITLE];
					}
					if (val.HasValue(OptionsHelper.LIBRARY_COMPANY, typeof(string)))
					{
						s_projectOptionsKey[OptionsHelper.LIBRARY_COMPANY] = (string)val[OptionsHelper.LIBRARY_COMPANY];
					}
					if (val.HasValue(OptionsHelper.LIBRARY_VERSION, typeof(string)))
					{
						s_projectOptionsKey[OptionsHelper.LIBRARY_VERSION] = (string)val[OptionsHelper.LIBRARY_VERSION];
					}
					if (val.HasValue(OptionsHelper.LIBRARY_NAMESPACE, typeof(string)))
					{
						s_projectOptionsKey[OptionsHelper.LIBRARY_NAMESPACE] = (string)val[OptionsHelper.LIBRARY_NAMESPACE];
					}
					if (val.HasValue(OptionsHelper.CALCACTIVETRANSONLY, typeof(string)))
					{
						s_projectOptionsKey[OptionsHelper.CALCACTIVETRANSONLY] = (bool)val[OptionsHelper.CALCACTIVETRANSONLY];
					}
					IMetaObject val2 = null;
					try
					{
						val2 = OptionsHelper.GetOptionsObjectToModify(((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle);
						if (val2 == null || !val2.IsToModify)
						{
							break;
						}
						IObject @object = val2.Object;
						IWorkspaceObject val3 = (IWorkspaceObject)(object)((@object is IWorkspaceObject) ? @object : null);
						Debug.Assert(val3 != null);
						using ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream();
						APEnvironment.OptionStorage.Save((OptionRoot)0, (Stream)chunkedMemoryStream);
						val3.OptionData = chunkedMemoryStream.ToArray();
						break;
					}
					catch (Exception)
					{
						break;
					}
					finally
					{
						if (val2 != null)
						{
							APEnvironment.ObjectMgr.SetObject(val2, true, (object)null);
						}
					}
				}
			}
		}
	}

	private static void OnProjectClosed(object sender, ProjectClosedEventArgs e)
	{
		IProject primaryProject = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject;
		if (primaryProject != null && e.ProjectHandle == primaryProject.Handle)
		{
			s_projectOptionsKey = null;
		}
	}

	protected virtual void OnElementAdded(SFCElementEventArgs e)
	{
		if (_ehElementAdded != null)
		{
			_ehElementAdded.Invoke(this, e);
		}
	}

	protected virtual void OnElementRemoved(SFCElementEventArgs e)
	{
		if (_ehElementRemoved != null)
		{
			_ehElementRemoved.Invoke(this, e);
		}
	}

	protected virtual void OnItemIdChanged(SFCItemIdChangedEventArgs e)
	{
		if (_ehItemIdChanged != null)
		{
			_ehItemIdChanged.Invoke(this, e);
		}
	}

	protected virtual void OnAttributeValueChanged(SFCAttributeValueChangedEventArgs e)
	{
		if (_ehAttributeValueChanged != null)
		{
			_ehAttributeValueChanged.Invoke(this, e);
		}
	}

	private void HandleElementAdded(object sender, SFCElementEventArgs e)
	{
		StoreEnumTemplates(e.Element);
		AttachToEvents(e.Element);
		AddIds(e.Element);
		OnElementAdded(e);
	}

	private void HandleElementRemoved(object sender, SFCElementEventArgs e)
	{
		OnElementRemoved(e);
		DetachFromEvents(e.Element);
		RemoveIds(e.Element);
	}

	private void HandleItemIdChanged(object sender, SFCItemIdChangedEventArgs e)
	{
		AddItem(e.Item);
		OnItemIdChanged(e);
	}

	private void HandleAttributeAdded(object sender, SFCAttributeEventArgs e)
	{
		StoreEnumTemplates(e.Element);
		AddIds(e.Element);
	}

	private void HandleAttributeValueChanged(object sender, SFCAttributeValueChangedEventArgs e)
	{
		OnAttributeValueChanged(e);
	}

	private void AttachToEvents(ISFCElement element)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		Debug.Assert(element != null);
		SFCEventProcessor sFCEventProcessor = new SFCEventProcessor(new SFCElementEventHandler(HandleElementAdded), new SFCElementEventHandler(HandleElementRemoved), new SFCItemIdChangedEventHandler(HandleItemIdChanged), new SFCAttributeEventHandler(HandleAttributeAdded), new SFCAttributeValueChangedEventHandler(HandleAttributeValueChanged), bAttach: true);
		element.Accept((ISFCElementVisitor)(object)sFCEventProcessor);
	}

	private void DetachFromEvents(ISFCElement element)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		//IL_004b: Expected O, but got Unknown
		Debug.Assert(element != null);
		SFCEventProcessor sFCEventProcessor = new SFCEventProcessor(new SFCElementEventHandler(HandleElementAdded), new SFCElementEventHandler(HandleElementRemoved), new SFCItemIdChangedEventHandler(HandleItemIdChanged), new SFCAttributeEventHandler(HandleAttributeAdded), new SFCAttributeValueChangedEventHandler(HandleAttributeValueChanged), bAttach: false);
		element.Accept((ISFCElementVisitor)(object)sFCEventProcessor);
	}

	private void AddIds(ISFCElement element)
	{
		Debug.Assert(element != null);
		if (_idGenerator != null)
		{
			SFCIdProcessor sFCIdProcessor = new SFCIdProcessor((ISFCImplementationObject)(object)this, _idGenerator, SFCIdProcessorMode.AddNewIds);
			element.Accept((ISFCElementVisitor)(object)sFCIdProcessor);
			SFCHashProcessor sFCHashProcessor = new SFCHashProcessor(this, bRemove: false);
			element.Accept((ISFCElementVisitor)(object)sFCHashProcessor);
		}
	}

	private void RemoveIds(ISFCElement element)
	{
		SFCHashProcessor sFCHashProcessor = new SFCHashProcessor(this, bRemove: true);
		element.Accept((ISFCElementVisitor)(object)sFCHashProcessor);
	}

	private void StoreEnumTemplates(ISFCElement element)
	{
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		for (int i = 0; i < attributes.Length; i++)
		{
			IGenericValue value = attributes[i].Value;
			IEnumValue val = (IEnumValue)(object)((value is IEnumValue) ? value : null);
			if (val != null)
			{
				AddEnumTemplate(val.Template);
			}
		}
	}

	private void AddEnumTemplate(IEnumValueTemplate template)
	{
		if (!_enumTemplates.ContainsKey(template.TemplateGuid))
		{
			_enumTemplates[template.TemplateGuid] = template;
		}
	}

	private void GetErrorsAndWarnings()
	{
		TryToInsertSfcLibrary();
		string stPOU = null;
		IMetaObjectStub pOUObject = GetPOUObject();
		if (pOUObject != null)
		{
			stPOU = pOUObject.Name;
		}
		SFCErrorCollector sFCErrorCollector = new SFCErrorCollector((ISFCImplementationObject)(object)this, stPOU, IsPOUImplementation ? _ownerObject.MetaObject : null);
		((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCErrorCollector);
		sFCErrorCollector.CheckForGlobalErrors();
		_stErrorSnippet = sFCErrorCollector.Errors;
		_stWarningSnippet = sFCErrorCollector.Warnings;
		_sfcImplObjCorrected = null;
		SFCTransitionReferencesRemover sFCTransitionReferencesRemover = new SFCTransitionReferencesRemover();
		((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCTransitionReferencesRemover);
		if ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)4, (ushort)0) && (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)5, (ushort)90) || APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)0, (ushort)0))) || (sFCErrorCollector.ReparableTransitions.Length == 0 && sFCErrorCollector.ReparableSteps.Length == 0 && sFCErrorCollector.ReparableStepsCase3.Length == 0))
		{
			return;
		}
		ref ISFCImplementationObject sfcImplObjCorrected = ref _sfcImplObjCorrected;
		object obj = ((GenericObject)this).Clone();
		sfcImplObjCorrected = (ISFCImplementationObject)((obj is ISFCImplementationObject) ? obj : null);
		for (int i = 0; i < sFCErrorCollector.ReparableTransitions.Length; i++)
		{
			ISFCTransition val = sFCErrorCollector.ReparableTransitions[i];
			Debug.Assert(val != null);
			ISFCElement element = _sfcImplObjCorrected.GetElement(((ISFCItem)val).Id);
			ISFCTransition val2 = (ISFCTransition)(object)((element is ISFCTransition) ? element : null);
			Debug.Assert(val2 != null);
			ISFCElement element2 = _sfcImplObjCorrected.GetElement(((ISFCItem)val2).IdParent);
			ISFCSegment val3 = (ISFCSegment)(object)((element2 is ISFCSegment) ? element2 : null);
			Debug.Assert(val3 != null);
			int num = ((ISFCContainer)val3).Find(_sfcImplObjCorrected.GetElement(((ISFCItem)val2).Id));
			Debug.Assert(num > 0);
			ISFCSegmentElement element3 = val3.GetElement(num - 1);
			ISFCSegmentElement obj2 = ((element3 is ISFCBranch) ? element3 : null);
			Debug.Assert(obj2 != null);
			Debug.Assert(((ISFCBranch)obj2).SegmentCount > 1);
			((ISFCContainer)val3).Remove(num);
			((ISFCBranch)obj2).GetSegment(0).AppendElement((ISFCSegmentElement)(object)val2);
		}
		for (int j = 0; j < sFCErrorCollector.ReparableSteps.Length; j++)
		{
			ISFCStep val4 = sFCErrorCollector.ReparableSteps[j];
			Debug.Assert(val4 != null);
			ISFCElement element4 = _sfcImplObjCorrected.GetElement(((ISFCItem)val4).Id);
			ISFCStep val5 = (ISFCStep)(object)((element4 is ISFCStep) ? element4 : null);
			Debug.Assert(val5 != null);
			ISFCElement element5 = _sfcImplObjCorrected.GetElement(((ISFCItem)val5).IdParent);
			ISFCSegment val6 = (ISFCSegment)(object)((element5 is ISFCSegment) ? element5 : null);
			Debug.Assert(val6 != null);
			int num2 = ((ISFCContainer)val6).Find(_sfcImplObjCorrected.GetElement(((ISFCItem)val5).Id));
			Debug.Assert(num2 > 0);
			ISFCElement element6 = _sfcImplObjCorrected.GetElement(((ISFCItem)val6).IdParent);
			ISFCBranch val7 = (ISFCBranch)(object)((element6 is ISFCBranch) ? element6 : null);
			Debug.Assert(val7 != null);
			ISFCElement element7 = _sfcImplObjCorrected.GetElement(((ISFCItem)val7).IdParent);
			ISFCElement obj3 = ((element7 is ISFCSegment) ? element7 : null);
			Debug.Assert(obj3 != null);
			((ISFCContainer)val6).Remove(num2);
			((ISFCSegment)obj3).AppendElement((ISFCSegmentElement)(object)val5);
		}
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)5, (ushort)0))
		{
			for (int k = 0; k < sFCErrorCollector.ReparableStepsCase3.Length; k++)
			{
				ISFCStep val8 = sFCErrorCollector.ReparableStepsCase3[k];
				Debug.Assert(val8 != null);
				ISFCElement element8 = _sfcImplObjCorrected.GetElement(((ISFCItem)val8).Id);
				ISFCStep val9 = (ISFCStep)(object)((element8 is ISFCStep) ? element8 : null);
				Debug.Assert(val9 != null);
				ISFCElement element9 = _sfcImplObjCorrected.GetElement(((ISFCItem)val9).IdParent);
				ISFCSegment val10 = (ISFCSegment)(object)((element9 is ISFCSegment) ? element9 : null);
				Debug.Assert(val10 != null);
				int num3 = ((ISFCContainer)val10).Find(_sfcImplObjCorrected.GetElement(((ISFCItem)val9).Id));
				Debug.Assert(num3 > 0);
				ISFCElement element10 = _sfcImplObjCorrected.GetElement(((ISFCItem)val10).IdParent);
				ISFCBranch val11 = (ISFCBranch)(object)((element10 is ISFCBranch) ? element10 : null);
				Debug.Assert(val11 != null);
				ISFCElement element11 = _sfcImplObjCorrected.GetElement(((ISFCItem)val11).IdParent);
				ISFCElement obj4 = ((element11 is ISFCSegment) ? element11 : null);
				Debug.Assert(obj4 != null);
				int num4 = ((ISFCContainer)obj4).Find((ISFCElement)(object)val11);
				Debug.Assert(num4 > 0);
				((ISFCContainer)val10).Remove(num3);
				((ISFCSegment)obj4).InsertElement(num4 + 1, (ISFCSegmentElement)(object)val9);
			}
		}
		_stDeclarationSnippet = null;
		sFCErrorCollector = new SFCErrorCollector(_sfcImplObjCorrected, stPOU, IsPOUImplementation ? _ownerObject.MetaObject : null);
		((ISFCElement)RootAlternative).Accept((ISFCElementVisitor)(object)sFCErrorCollector);
		sFCErrorCollector.CheckForGlobalErrors();
		_stErrorSnippet = sFCErrorCollector.Errors;
		_stWarningSnippet = sFCErrorCollector.Warnings;
		((SFCImplementationObject)(object)_sfcImplObjCorrected).ClearAllItems();
		SFCHashProcessor sFCHashProcessor = new SFCHashProcessor((SFCImplementationObject)(object)_sfcImplObjCorrected, bRemove: false);
		((ISFCElement)RootAlternative).Accept((ISFCElementVisitor)(object)sFCHashProcessor);
		SFCTransitionReferencesSetter sFCTransitionReferencesSetter = new SFCTransitionReferencesSetter(((SFCImplementationObject)(object)_sfcImplObjCorrected).AllItems);
		((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCTransitionReferencesSetter);
	}

	private void TryToInsertSfcLibrary()
	{
		int handle = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		if (handle != _ownerObject.MetaObject.ProjectHandle)
		{
			return;
		}
		Guid parentObjectGuid = _ownerObject.MetaObject.ParentObjectGuid;
		while (parentObjectGuid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(handle, parentObjectGuid);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				break;
			}
			parentObjectGuid = metaObjectStub.ParentObjectGuid;
		}
		string text = "IecSfc";
		string text2 = OptionsHelper.DEFAULT_LIBTITLE + ", " + OptionsHelper.DEFAULT_LIBVERSION + " (" + OptionsHelper.DEFAULT_LIBCOMPANY + ")";
		if (APEnvironment.Engine.OEMCustomization.HasValue("SFC", "IecSfcPlaceholderLibrary"))
		{
			text = APEnvironment.Engine.OEMCustomization.GetStringValue("SFC", "IecSfcPlaceholderLibrary");
			if (APEnvironment.Engine.OEMCustomization.HasValue("SFC", "IecSfcDefaultLibrary"))
			{
				text2 = APEnvironment.Engine.OEMCustomization.GetStringValue("SFC", "IecSfcDefaultLibrary");
			}
		}
		if (Common.UseSimpleLibraryHandling)
		{
			string text3 = APEnvironment.LibraryLoader.LoadPlaceholderLibrary(text, text2, handle, parentObjectGuid, Guid.Empty, true);
			if (!string.IsNullOrEmpty(text3))
			{
				string stTitle = default(string);
				string text4 = default(string);
				string stCompany = default(string);
				((ILibraryLoader3)APEnvironment.LibraryLoader).ParseDisplayName(text3, ref stTitle, ref text4, ref stCompany);
				if (parentObjectGuid != Guid.Empty)
				{
					IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(handle, parentObjectGuid);
					Debug.Assert(metaObjectStub2 != null);
					Guid[] subObjectGuids = metaObjectStub2.SubObjectGuids;
					foreach (Guid guid in subObjectGuids)
					{
						IMetaObjectStub metaObjectStub3 = APEnvironment.ObjectMgr.GetMetaObjectStub(handle, guid);
						Debug.Assert(metaObjectStub3 != null);
						if (typeof(ILibManObject).IsAssignableFrom(metaObjectStub3.ObjectType))
						{
							RemoveLibs(handle, guid, stTitle, stCompany);
						}
					}
				}
				else
				{
					Guid topLevelLibMan = GetTopLevelLibMan(handle);
					RemoveLibs(handle, topLevelLibMan, stTitle, stCompany);
				}
			}
		}
		else
		{
			SFCProperty sFCProperty = GetSFCProperty();
			if (sFCProperty != null && sFCProperty.LibTitle != null && sFCProperty.LibTitle.Length > 0 && sFCProperty.LibVersion != null && sFCProperty.LibVersion.Length > 0)
			{
				LStringBuilder lStringBuilder = new LStringBuilder();
				lStringBuilder.AppendFormat("{0}, {1}", sFCProperty.LibTitle, sFCProperty.LibVersion);
				string libCompany = sFCProperty.LibCompany;
				if (libCompany != null && libCompany.Length > 0)
				{
					lStringBuilder.AppendFormat(" ({0})", libCompany);
				}
				TryToInsertLibrary(handle, parentObjectGuid, lStringBuilder.ToString(), bSystemLibrary: true);
				APEnvironment.LibraryLoader.UnloadSystemPlaceholderLibrary(text, handle, parentObjectGuid, Guid.Empty);
			}
		}
		if (Common.UseAnalyzationFeature)
		{
			string text5 = "Analyzation";
			string text6 = "Analyzation";
			string text7 = "System";
			string text8 = "3.5.2.0";
			string text9 = text6 + ", " + text8 + " (" + text7 + ")";
			APEnvironment.LibraryLoader.LoadPlaceholderLibrary(text5, text9, handle, parentObjectGuid, Guid.Empty, true);
		}
	}

	private void RemoveLibs(int nProjectHandle, Guid guidLibMan, string stTitle, string stCompany)
	{
		IObject @object = APEnvironment.ObjectMgr.GetObjectToRead(nProjectHandle, guidLibMan).Object;
		ILibManObject val = (ILibManObject)(object)((@object is ILibManObject) ? @object : null);
		List<long> list = new List<long>();
		if (val != null)
		{
			ILibManItem[] allLibraries = val.GetAllLibraries(false);
			string b = default(string);
			string text = default(string);
			string b2 = default(string);
			foreach (ILibManItem val2 in allLibraries)
			{
				if (val2 is IManagedLibManItem)
				{
					((ILibraryLoader3)APEnvironment.LibraryLoader).ParseDisplayName(val2.Name, ref b, ref text, ref b2);
					if (string.Equals(stTitle, b, StringComparison.OrdinalIgnoreCase) && string.Equals(stCompany, b2, StringComparison.OrdinalIgnoreCase))
					{
						list.Add(val2.Id);
					}
				}
			}
		}
		if (list.Count <= 0)
		{
			return;
		}
		IMetaObject val3 = null;
		try
		{
			val3 = APEnvironment.ObjectMgr.GetObjectToModify(nProjectHandle, guidLibMan);
			Debug.Assert(val3 != null);
			IObject object2 = val3.Object;
			ILibManObject val4 = (ILibManObject)(object)((object2 is ILibManObject) ? object2 : null);
			if (val4 == null)
			{
				return;
			}
			foreach (long item in list)
			{
				val4.Remove(item);
			}
		}
		catch
		{
		}
		finally
		{
			if (val3 != null)
			{
				APEnvironment.ObjectMgr.SetObject(val3, true, (object)null);
			}
		}
	}

	private void TryToInsertLibrary(int nProjectHandle, Guid objectGuid, string stLibrary, bool bSystemLibrary)
	{
		try
		{
			((ILibraryLoader)APEnvironment.LibraryLoader).LoadLibrary(stLibrary, nProjectHandle, objectGuid, bSystemLibrary);
		}
		catch
		{
		}
	}

	private static Guid GetTopLevelLibMan(int nProjectHandle)
	{
		Guid[] allObjects = APEnvironment.ObjectMgr.GetAllObjects(nProjectHandle);
		Debug.Assert(allObjects != null);
		Guid[] array = allObjects;
		foreach (Guid guid in array)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(nProjectHandle, guid);
			Debug.Assert(metaObjectStub != null);
			if (metaObjectStub.ParentObjectGuid == Guid.Empty && typeof(ILibManObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				return guid;
			}
		}
		return Guid.Empty;
	}

	public SFCProperty GetSFCProperty()
	{
		int projectHandle = _ownerObject.MetaObject.ProjectHandle;
		Guid guid = _ownerObject.MetaObject.ObjectGuid;
		SFCProperty sFCProperty = null;
		while (guid != Guid.Empty && APEnvironment.ObjectMgr.ExistsObject(projectHandle, guid))
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, guid);
			if (typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType) || typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				sFCProperty = metaObjectStub.GetProperty(SFCProperty.Guid) as SFCProperty;
				break;
			}
			guid = metaObjectStub.ParentObjectGuid;
		}
		if (sFCProperty == null)
		{
			sFCProperty = new SFCProperty();
		}
		return sFCProperty;
	}

	public IMetaObjectStub GetPOUObject()
	{
		int projectHandle = _ownerObject.MetaObject.ProjectHandle;
		Guid guid = _ownerObject.MetaObject.ObjectGuid;
		try
		{
			while (guid != Guid.Empty)
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, guid);
				if (typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					return metaObjectStub;
				}
				guid = metaObjectStub.ParentObjectGuid;
			}
		}
		catch (InvalidProjectHandleException)
		{
			return null;
		}
		return null;
	}

	private void ClearAllItems()
	{
		_idToItem.Clear();
	}

	public bool Supports(Type operation)
	{
		return RefactoringHelper3.SupportsStandardOperationForText(operation);
	}

	public bool Perform(RefactoringExecutionPerformerEventArgs refactoringEvent, ICrossRefCollection crossReferences)
	{
		IList<KeyValuePair<long, string>> list = new LList<KeyValuePair<long, string>>();
		IList<bool> list2 = new LList<bool>();
		bool flag = false;
		SFCSnippetsCollector sFCSnippetsCollector = new SFCSnippetsCollector();
		_root.Accept((ISFCElementVisitor)(object)sFCSnippetsCollector);
		list = sFCSnippetsCollector.Snippets;
		flag = RefactoringHelper3.PerformStandardOperationForTextSnippets(refactoringEvent, crossReferences, _ownerObject.MetaObject.ObjectGuid, list, ref list2);
		if (flag)
		{
			for (int i = 0; i < list.Count; i++)
			{
				if (list2[i])
				{
					KeyValuePair<long, string> keyValuePair = list[i];
					_ = keyValuePair.Key;
					string value = keyValuePair.Value;
					ISFCItem obj = FindItem(keyValuePair.Key);
					ISFCItem obj2 = ((obj is ISFCAttribute) ? obj : null);
					Debug.Assert(obj2 != null);
					((ISFCAttribute)obj2).Value.Value = value;
				}
			}
		}
		return flag;
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(long nPosition, int nLength)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
		ISFCElement element = GetElement(nPositionId);
		if (element != null)
		{
			SFCTextsCollector sFCTextsCollector = new SFCTextsCollector((ISFCImplementationObject)(object)this);
			element.Accept((ISFCElementVisitor)(object)sFCTextsCollector);
			return sFCTextsCollector.TextBlocks;
		}
		return (SearchableTextBlock[])(object)new SearchableTextBlock[0];
	}

	public IList<ILocalizableText> GetLocalizableTexts(LocalizationEventArgs args)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		LList<ILocalizableText> lList = new LList<ILocalizableText>();
		if (APEnvironment.LocalizationManagerOrNull != null)
		{
			SFCTranslationCollector sFCTranslationCollector = new SFCTranslationCollector((ISFCImplementationObject)(object)this, args.Content);
			((ISFCElement)Root).Accept((ISFCElementVisitor)(object)sFCTranslationCollector);
			ILocalizableText val = null;
			foreach (string item in sFCTranslationCollector.Result)
			{
				val = Common.TranslationHelper.CreateText(item);
				Common.TranslationHelper.AddToResultWithPositionCheck(args, OwnerObject.MetaObject.ObjectGuid, val, 1, (IList<ILocalizableText>)lList);
			}
		}
		return lList;
	}

	private static void OnSVNodesPastingInterception(object sender, SVNodesPastingEventArgs e)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Expected O, but got Unknown
		if (e.ObjectsToPaste == null)
		{
			return;
		}
		int projectHandle = e.ProjectHandle;
		try
		{
			LList<IMetaObjectStub> lList = new LList<IMetaObjectStub>();
			foreach (IPastedObject2 item in e.ObjectsToPaste)
			{
				IPastedObject2 val = item;
				if (!APEnvironment.ObjectMgr.ExistsObject(projectHandle, ((IPastedObject)val).ObjectGuid))
				{
					continue;
				}
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(e.ProjectHandle, ((IPastedObject)val).ObjectGuid);
				if (typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType))
				{
					Type[] embeddedObjectTypes = metaObjectStub.EmbeddedObjectTypes;
					if (embeddedObjectTypes != null && embeddedObjectTypes.Length == 1 && typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]))
					{
						lList.Add(metaObjectStub);
					}
				}
			}
			LHashSet<ISFCObjectReference> lHashSet = new LHashSet<ISFCObjectReference>();
			foreach (IMetaObjectStub item2 in lList)
			{
				IMetaObjectStub pOUObject = Common.GetPOUObject(item2.ProjectHandle, item2.ObjectGuid);
				if (ObjectIsToPaste(e.ObjectsToPaste, pOUObject.ObjectGuid) == null)
				{
					AddAdditionalObjects(lHashSet, item2, e.ObjectsToPaste);
				}
			}
			LDictionary<Guid, Guid> lDictionary = new LDictionary<Guid, Guid>();
			Guid guid2 = default(Guid);
			foreach (ISFCObjectReference item3 in lHashSet)
			{
				IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(projectHandle, item3.ObjectGuid);
				IMetaObjectStub metaObjectStub2 = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, e.SelectedNodeGuid);
				if (metaObjectStub2 == null)
				{
					continue;
				}
				Guid guid = Guid.NewGuid();
				string uniqueName = APEnvironment.ObjectMgr.GetUniqueName(projectHandle, metaObjectStub2.ObjectGuid, metaObjectStub2.Namespace, objectToRead.Name, ref guid2);
				APEnvironment.ObjectMgr.AddObject(projectHandle, metaObjectStub2.ObjectGuid, guid, objectToRead.Object, uniqueName, -1);
				lDictionary[objectToRead.ObjectGuid] = guid;
				IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(projectHandle, guid);
				try
				{
					IObjectProperty[] properties = objectToRead.Properties;
					foreach (IObjectProperty val2 in properties)
					{
						objectToModify.AddProperty(val2);
					}
				}
				finally
				{
					if (objectToModify != null && objectToModify.IsToModify)
					{
						APEnvironment.ObjectMgr.SetObject(objectToModify, true, (object)null);
					}
				}
				if (!(item3.Name != uniqueName))
				{
					continue;
				}
				IPastedObject2 val3 = ObjectIsToPaste(e.ObjectsToPaste, item3.OwnerObjectGuid);
				if (val3 != null)
				{
					IObject @object = ((IPastedObject)val3).Object;
					IObject obj = ((@object is IActionObject) ? @object : null);
					Debug.Assert(obj != null);
					IImplementationObject implementation = ((IActionObject)obj).Implementation;
					IImplementationObject obj2 = ((implementation is ISFCImplementationObject) ? implementation : null);
					Debug.Assert(obj2 != null);
					ISFCItem obj3 = ((ISFCImplementationObject)obj2).FindItem(((ISFCItem)item3.Attribute).Id);
					ISFCItem obj4 = ((obj3 is ISFCAttribute) ? obj3 : null);
					Debug.Assert(obj4 != null);
					((ISFCAttribute)obj4).Value.Value = uniqueName;
					continue;
				}
				Guid value = Guid.Empty;
				lDictionary.TryGetValue(item3.OwnerObjectGuid, out value);
				Debug.Assert(value != Guid.Empty);
				IMetaObject val4 = null;
				try
				{
					val4 = APEnvironment.ObjectMgr.GetObjectToModify(projectHandle, value);
					IObject object2 = val4.Object;
					IObject obj5 = ((object2 is IActionObject) ? object2 : null);
					Debug.Assert(obj5 != null);
					IImplementationObject implementation2 = ((IActionObject)obj5).Implementation;
					IImplementationObject obj6 = ((implementation2 is ISFCImplementationObject) ? implementation2 : null);
					Debug.Assert(obj6 != null);
					ISFCItem obj7 = ((ISFCImplementationObject)obj6).FindItem(((ISFCItem)item3.Attribute).Id);
					ISFCItem obj8 = ((obj7 is ISFCAttribute) ? obj7 : null);
					Debug.Assert(obj8 != null);
					((ISFCAttribute)obj8).Value.Value = uniqueName;
				}
				finally
				{
					if (val4 != null && val4.IsToModify)
					{
						APEnvironment.ObjectMgr.SetObject(val4, true, (object)null);
					}
				}
			}
		}
		catch
		{
			e.ObjectsToPaste.Clear();
		}
	}

	private static IPastedObject2 ObjectIsToPaste(ArrayList alObjectsToPaste, Guid guidObject)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Expected O, but got Unknown
		foreach (IPastedObject2 item in alObjectsToPaste)
		{
			IPastedObject2 val = item;
			if (((IPastedObject)val).ObjectGuid == guidObject)
			{
				return val;
			}
		}
		return null;
	}

	private static void AddAdditionalObjects(LHashSet<ISFCObjectReference> objReferences, IMetaObjectStub mosAction, ArrayList alObjectsToPaste)
	{
		IObject @object = APEnvironment.ObjectMgr.GetObjectToRead(mosAction.ProjectHandle, mosAction.ObjectGuid).Object;
		IActionObject val = (IActionObject)(object)((@object is IActionObject) ? @object : null);
		if (val == null)
		{
			return;
		}
		SFCEmbeddedObjectsReferenceCollector sFCEmbeddedObjectsReferenceCollector = new SFCEmbeddedObjectsReferenceCollector();
		sFCEmbeddedObjectsReferenceCollector.Initialize(mosAction.ProjectHandle, mosAction.ObjectGuid, (ObjectsCollectorModes)31, bEmbeddedOnly: true);
		IImplementationObject implementation = val.Implementation;
		((ISFCElement)((ISFCImplementationObject)((implementation is ISFCImplementationObject) ? implementation : null)).Root).Accept((ISFCElementVisitor)(object)sFCEmbeddedObjectsReferenceCollector);
		foreach (ISFCObjectReference reference in sFCEmbeddedObjectsReferenceCollector.References)
		{
			if (ObjectIsToPaste(alObjectsToPaste, reference.ObjectGuid) == null)
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(mosAction.ProjectHandle, reference.ObjectGuid);
				objReferences.Add(reference);
				AddAdditionalObjects(objReferences, metaObjectStub, alObjectsToPaste);
			}
		}
	}
}
