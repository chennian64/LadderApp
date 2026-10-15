using System;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

internal class CheckedStringAttribute : ICheckedAttribute, IAttribute
{
	private string _name;

	private string _description;

	private Version _requiredCompilerVersion;

	private AttributeScope _scope;

	public string Description => _description;

	public Version RequiredCompilerVersion => _requiredCompilerVersion;

	public AttributeScope Scope => _scope;

	public string Name => _name;

	public CheckedStringAttribute(string name, string description, Version requiredCompilerVersion, AttributeScope scope)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		_name = name;
		_description = description;
		_requiredCompilerVersion = requiredCompilerVersion;
		_scope = scope;
	}

	public bool CheckValue(string value, AttributeScope scope, ISignature signature, IVariable variable, out string error)
	{
		if (string.IsNullOrWhiteSpace(value))
		{
			error = string.Format(Strings.AttributeEmpty, Name);
			return false;
		}
		error = string.Empty;
		return true;
	}
}
