using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCObject;

public abstract class AbstractCFCPin : AbstractCFCItem, ICFCPin2, ICFCPin, ICFCItem, IGenericObject, IArchivable, ICloneable, IComparable
{
	[DefaultSerialization("Negated")]
	[StorageVersion("3.3.0.0")]
	[StorageDefaultValue(false)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bNegated;

	[DefaultSerialization("SetReset")]
	[StorageVersion("3.3.0.0")]
	[StorageDefaultValue(/*Could not decode attribute arguments.*/)]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected SetReset _setReset;

	[DefaultSerialization("SetResetRef")]
	[StorageVersion("3.5.1.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	[StorageDefaultValue(/*Could not decode attribute arguments.*/)]
	protected SetResetRef _setResetRef;

	[DefaultSerialization("PretendsToBeConnected")]
	[StorageVersion("3.5.3.0")]
	[StorageIgnorable]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected bool _bPretendsToBeConnected;

	public abstract PinDirection Direction { get; }

	public abstract bool HasSetReset { get; }

	public bool Negated
	{
		get
		{
			return _bNegated;
		}
		set
		{
			//IL_002f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0039: Expected O, but got Unknown
			if (value != _bNegated)
			{
				bool bNegated = _bNegated;
				_bNegated = value;
				OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "Negated", (object)bNegated, (object)_bNegated));
			}
		}
	}

	public SetReset SetReset
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _setReset;
		}
		set
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_0017: Unknown result type (might be due to invalid IL or missing references)
			//IL_0019: Unknown result type (might be due to invalid IL or missing references)
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			//IL_002e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0038: Unknown result type (might be due to invalid IL or missing references)
			//IL_0042: Expected O, but got Unknown
			if (HasSetReset)
			{
				SetReset setReset = SetReset;
				SetSetResetRef((SetResetRef)value);
				if (setReset != SetReset)
				{
					OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "SetReset", (object)setReset, (object)SetReset));
				}
			}
		}
	}

	public SetResetRef SetResetRef
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return GetSetResetRef();
		}
		set
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_0017: Unknown result type (might be due to invalid IL or missing references)
			//IL_0019: Unknown result type (might be due to invalid IL or missing references)
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			//IL_002e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0038: Unknown result type (might be due to invalid IL or missing references)
			//IL_0042: Expected O, but got Unknown
			if (HasSetReset)
			{
				SetResetRef setResetRef = SetResetRef;
				SetSetResetRef(value);
				if (setResetRef != SetResetRef)
				{
					OnItemChanged(new CFCItemChangedEventArgs((ICFCItem)(object)this, "SetResetRef", (object)setResetRef, (object)SetResetRef));
				}
			}
		}
	}

	public override string Declarations => null;

	public override string Statements => null;

	public override string StatementsNoErrors => null;

	public override string FullStatementsNotImplicit => null;

	public override string PragmaStatements => null;

	public override bool HasExecutionOrder => false;

	public override IInputAssistantCategory[] InputAssistantCategories => null;

	private void SetSetResetRef(SetResetRef srr)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0002: Invalid comparison between Unknown and I4
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		if ((int)srr == 3)
		{
			_setReset = (SetReset)0;
			_setResetRef = (SetResetRef)3;
		}
		else
		{
			_setReset = (SetReset)srr;
			_setResetRef = (SetResetRef)0;
		}
	}

	private SetResetRef GetSetResetRef()
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if ((int)_setResetRef == 0)
		{
			return (SetResetRef)_setReset;
		}
		return _setResetRef;
	}

	public override string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public override IStatement GetDeclarations(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetStatements(ICFCLanguageModelBuilder builder)
	{
		return null;
	}

	public override IStatement GetPragmaStatements(ICFCLanguageModelBuilder builder)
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

	public override void Accept(ICFCItemVisitor visitor)
	{
		if (visitor == null)
		{
			throw new ArgumentNullException("visitor");
		}
		visitor.Visit((ICFCPin)(object)this);
	}
}
