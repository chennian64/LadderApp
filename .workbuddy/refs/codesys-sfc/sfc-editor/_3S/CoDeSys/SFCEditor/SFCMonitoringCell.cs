using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.SFCEditor;

public abstract class SFCMonitoringCell : SFCCell
{
	private string _stExpression;

	private IOnlineVarRef _onlinevarref;

	public string Expression
	{
		get
		{
			return _stExpression;
		}
		set
		{
			_stExpression = value;
		}
	}

	public IOnlineVarRef OnlineVarRef
	{
		get
		{
			return _onlinevarref;
		}
		set
		{
			_onlinevarref = value;
		}
	}

	protected virtual bool IsValid
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0025: Unknown result type (might be due to invalid IL or missing references)
			//IL_002b: Invalid comparison between Unknown and I4
			if (_onlinevarref != null && (int)_onlinevarref.State == 0)
			{
				return (int)((IType)_onlinevarref.Expression.Type).Class == 0;
			}
			return false;
		}
	}

	public override bool OnlineActive => OnlineVarRefActive(_onlinevarref);

	public SFCMonitoringCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}
}
