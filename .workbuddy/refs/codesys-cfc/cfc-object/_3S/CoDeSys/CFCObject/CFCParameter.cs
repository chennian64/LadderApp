using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{16471219-97CE-4580-8682-E60492A6D970}")]
[StorageVersion("3.3.0.0")]
public class CFCParameter : AbstractCFCItem, ICFCParameter2, ICFCParameter, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("Identifier")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stIdentifier;

	[DefaultSerialization("Value")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stValue;

	[DefaultSerialization("InitialValue")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stInitialValue;

	[DefaultSerialization("Type")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private IType _type;

	[DefaultSerialization("Origin")]
	[StorageVersion("3.5.7.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private ParameterOrigin _origin;

	public string Identifier
	{
		get
		{
			return _stIdentifier;
		}
		set
		{
			_stIdentifier = value;
		}
	}

	public string Value
	{
		get
		{
			return _stValue;
		}
		set
		{
			_stValue = value;
		}
	}

	public string InitialValue
	{
		get
		{
			return _stInitialValue;
		}
		set
		{
			_stInitialValue = value;
		}
	}

	public IType Type
	{
		get
		{
			return _type;
		}
		set
		{
			_type = value;
		}
	}

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => (IInputAssistantCategory[])(object)new IInputAssistantCategory[1] { (IInputAssistantCategory)APEnvironment.CreateVariablesInputAssistantCategory() };

	public string Category { get; set; }

	public string Unit { get; set; }

	public string Min { get; set; }

	public string Max { get; set; }

	public string Description { get; set; }

	public string Instance { get; set; }

	public ParameterOrigin Origin
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _origin;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_origin = value;
		}
	}

	public override void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCParameter)(object)this);
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public override string GetExpression(int nIndex)
	{
		return null;
	}

	public override IExpression GetExpression(ICFCLanguageModelBuilder builder, int index)
	{
		return null;
	}

	public override bool IsExpressionAnImplicitVariable(ICFCLanguageModelBuilder builder, int index)
	{
		return false;
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}
}
