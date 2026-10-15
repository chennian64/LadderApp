using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCObject;

public abstract class AbstractCFCItem : GenericObject2, ICFCItem6, ICFCItem5, ICFCItem4, ICFCItem3, ICFCItem2, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ICanProvideStructuredLanguageModel2, ICanProvideStructuredLanguageModel, ICFCModification
{
	[DefaultSerialization("Id")]
	[StorageVersion("3.3.0.0")]
	[StorageDefaultValue(-1L)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected long _nId = -1L;

	protected Guid? _elementGroupId;

	private bool _bAdded;

	private bool _bDeleted;

	private bool _bChanged;

	private bool _bAccepted;

	private bool _bDeletedAfter;

	private bool _bDeletedBefore;

	protected Rectangle _bounds;

	private ICFCItemList _owningList;

	private static readonly TypeConverter RECTANGLE_CONVERTER = TypeDescriptor.GetConverter(typeof(Rectangle));

	private WeakMulticastDelegate _ehItemChanged;

	public abstract string Declarations { get; }

	public abstract string Statements { get; }

	public abstract string StatementsNoErrors { get; }

	public abstract string FullStatementsNotImplicit { get; }

	public abstract bool HasExecutionOrder { get; }

	public abstract string PragmaStatements { get; }

	public abstract IInputAssistantCategory[] InputAssistantCategories { get; }

	public virtual string ParameterInitializationDeclaration => null;

	public Rectangle Bounds
	{
		get
		{
			return _bounds;
		}
		set
		{
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			//IL_003e: Expected O, but got Unknown
			if (value != _bounds)
			{
				Rectangle bounds = _bounds;
				_bounds = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "Bounds", (object)bounds, (object)_bounds));
			}
		}
	}

	[DefaultSerialization("Bounds")]
	[StorageVersion("3.3.0.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string _Bounds
	{
		get
		{
			return RECTANGLE_CONVERTER.ConvertToInvariantString(_bounds);
		}
		set
		{
			_bounds = (Rectangle)RECTANGLE_CONVERTER.ConvertFromInvariantString(value);
		}
	}

	public long Id
	{
		get
		{
			return _nId;
		}
		set
		{
			_nId = value;
		}
	}

	public ICFCItemList OwningList
	{
		get
		{
			return _owningList;
		}
		set
		{
			_owningList = value;
		}
	}

	protected ICFCImplementationObject Object
	{
		get
		{
			//IL_0022: Unknown result type (might be due to invalid IL or missing references)
			//IL_0028: Expected O, but got Unknown
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			//IL_0041: Unknown result type (might be due to invalid IL or missing references)
			for (object obj = ((OwningList != null) ? OwningList.Owner : null); obj != null; obj = ((((ICFCItem)obj).OwningList != null) ? ((ICFCItem)obj).OwningList.Owner : null))
			{
				if (obj is ICFCImplementationObject)
				{
					return (ICFCImplementationObject)obj;
				}
				if (!(obj is ICFCItem))
				{
					break;
				}
			}
			return null;
		}
	}

	protected object Owner
	{
		get
		{
			if (_owningList == null)
			{
				return null;
			}
			return _owningList.Owner;
		}
	}

	protected internal string PositionPragma => "{p " + Id + "}";

	public bool Added
	{
		get
		{
			return _bAdded;
		}
		set
		{
			_bAdded = value;
		}
	}

	public bool Deleted
	{
		get
		{
			return _bDeleted;
		}
		set
		{
			_bDeleted = value;
		}
	}

	public bool Changed
	{
		get
		{
			return _bChanged;
		}
		set
		{
			_bChanged = value;
		}
	}

	public bool Accepted
	{
		get
		{
			return _bAccepted;
		}
		set
		{
			_bAccepted = value;
		}
	}

	public bool DeletedAfter
	{
		get
		{
			return _bDeletedAfter;
		}
		set
		{
			_bDeletedAfter = value;
		}
	}

	public bool DeletedBefore
	{
		get
		{
			return _bDeletedBefore;
		}
		set
		{
			_bDeletedBefore = value;
		}
	}

	public bool IsModified
	{
		get
		{
			if (!_bAccepted && !_bAdded && !_bChanged && !_bDeleted && !_bDeletedAfter)
			{
				return _bDeletedBefore;
			}
			return true;
		}
	}

	public Guid? ElementGroupId
	{
		get
		{
			return _elementGroupId;
		}
		set
		{
			_elementGroupId = value;
		}
	}

	public bool IsPartOfAGroup => _elementGroupId.HasValue;

	[DefaultSerialization("ElementGroupId")]
	[StorageVersion("3.5.3.40")]
	[StorageDefaultValue(null)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected string ElementGroupId_OnlyForSerialization
	{
		get
		{
			if (_elementGroupId.HasValue)
			{
				return _elementGroupId.Value.ToString();
			}
			return null;
		}
		set
		{
			Guid result;
			if (string.IsNullOrEmpty(value))
			{
				_elementGroupId = null;
			}
			else if (Guid.TryParse(value, out result))
			{
				_elementGroupId = result;
			}
			else
			{
				_elementGroupId = null;
			}
		}
	}

	public event CFCItemChangedEventHandler ItemChanged
	{
		add
		{
			_ehItemChanged = WeakMulticastDelegate.CombineUnique(_ehItemChanged, (Delegate)(object)value);
		}
		remove
		{
			_ehItemChanged = WeakMulticastDelegate.Remove(_ehItemChanged, (Delegate)(object)value);
		}
	}

	public abstract string GetContentString(ref short nOffset, ref int nLength, bool bWord);

	public abstract string GetExpression(int nIndex);

	public abstract void Accept(ICFCItemVisitor visitor);

	public abstract IStatement GetDeclarations(ICFCLanguageModelBuilder builder);

	public abstract IStatement GetStatements(ICFCLanguageModelBuilder builder);

	public abstract IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder);

	public abstract IExpression GetExpression(ICFCLanguageModelBuilder builder, int index);

	public abstract bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index);

	public virtual ISequenceStatement GetStructuredParameterInitializationDeclaration(ICFCLanguageModelBuilder4 builder)
	{
		return null;
	}

	public override bool Equals(object obj)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (obj is ICFCItem)
		{
			return ((ICFCItem)obj).Id == _nId;
		}
		return false;
	}

	public override int GetHashCode()
	{
		return _nId.GetHashCode();
	}

	protected virtual void OnItemChanged(CFCItemChangedEventArgs e)
	{
		if (_ehItemChanged != null)
		{
			_ehItemChanged.Invoke(this, e);
		}
	}

	protected IExprementPosition CreateExprementPosition(ILanguageModelBuilder builder)
	{
		return builder.CreateExprementPosition(Id);
	}

	protected static string GetErrorPragma(string stError)
	{
		if (stError == null)
		{
			throw new ArgumentNullException("stError");
		}
		LStringBuilder lStringBuilder = new LStringBuilder(stError.Length);
		foreach (char c in stError)
		{
			if (c == '\'')
			{
				lStringBuilder.Append("$'");
			}
			else
			{
				lStringBuilder.Append(c);
			}
		}
		return "{error '" + lStringBuilder.ToString() + "'}";
	}

	protected IExpression CreateCallExpressionEx(ILanguageModelBuilder3 builder, string callee, List<IAssignmentExpression> inputAssignments, List<IAssignmentExpression> outputAssignments)
	{
		if (inputAssignments == null)
		{
			inputAssignments = new List<IAssignmentExpression>();
		}
		if (outputAssignments == null)
		{
			outputAssignments = new List<IAssignmentExpression>();
		}
		IExprementPosition val = CreateExprementPosition((ILanguageModelBuilder)(object)builder);
		IExpression val2 = builder.ParseExpression(callee, true);
		return (IExpression)(object)((ILanguageModelBuilder)builder).CreateCallExpression(val, val2, (IExpression)null, (ICompiledType)null, inputAssignments, outputAssignments);
	}

	protected IStatement CreateCallStatementEx(ILanguageModelBuilder3 builder, string callee, List<IAssignmentExpression> inputAssignments, List<IAssignmentExpression> outputAssignments)
	{
		return (IStatement)(object)((ILanguageModelBuilder)builder).CreateExpressionStatement(CreateCallExpressionEx(builder, callee, inputAssignments, outputAssignments));
	}
}
