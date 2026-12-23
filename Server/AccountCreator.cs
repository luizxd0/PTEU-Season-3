using System;
using System.Data;
using System.Data.SqlClient;
using System.Drawing;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

internal sealed class AccountCreator : Form
{
    internal const string Connection = @"Data Source=.\PTPRISTON;Initial Catalog=UserDB;Integrated Security=True;Connect Timeout=5;Application Name=Priston Account Creator";
    readonly TextBox account = new TextBox(), password = new TextBox(), confirm = new TextBox();
    readonly ComboBox role = new ComboBox();
    readonly CheckBox vip = new CheckBox();
    readonly NumericUpDown days = new NumericUpDown();
    readonly Label details, status;
    readonly Button create = new Button();
    static readonly Color Ink = Color.FromArgb(26, 43, 60), Muted = Color.FromArgb(70, 89, 108);

    [STAThread]
    static void Main()
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new AccountCreator());
    }

    Label Caption(string text, int x, int y, int w, int h, Color color)
    {
        var label = new Label {Text=text, ForeColor=color, TextAlign=ContentAlignment.MiddleLeft, UseMnemonic=false};
        label.SetBounds(x,y,w,h);
        Controls.Add(label);
        return label;
    }

    void Field(string label, Control input, int y)
    {
        Caption(label,24,y,146,28,Ink);
        input.SetBounds(174,y,244,28);
        Controls.Add(input);
    }

    internal AccountCreator()
    {
        Text = "Priston Tale  |  Account Creator";
        Font = new Font("Segoe UI", 10);
        AutoScaleMode = AutoScaleMode.Dpi;
        AutoScaleDimensions = new SizeF(96,96);
        ClientSize = new Size(442,492);
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Color.White;
        var top = Caption("    Create account",0,0,442,64,Color.White);
        top.BackColor = Ink;
        top.Font = new Font("Segoe UI",16,FontStyle.Bold);
        Caption(@"Local server    .\PTPRISTON   /   UserDB",24,70,394,25,Muted);
        Field("Account name", account, 108);
        Field("Password", password, 150);
        Field("Repeat password", confirm, 192);
        password.UseSystemPasswordChar = confirm.UseSystemPasswordChar = true;
        Field("Account type", role, 234);
        role.DropDownStyle = ComboBoxStyle.DropDownList;
        role.Items.AddRange(new object[]{"Regular player","Moderator  /  GM 1","Game master  /  GM 2","Game master  /  GM 3","Administrator  /  GM 4"});
        details = Caption("",24,266,394,44,Muted);
        vip.Text = "Grant VIP";
        vip.SetBounds(24,318,145,28);
        Controls.Add(vip);
        days.SetBounds(174,318,96,28);
        days.Minimum=1; days.Maximum=3650; days.Value=30; days.Enabled=false;
        Controls.Add(days);
        Caption("days",280,318,110,28,Muted);
        vip.CheckedChanged += delegate {days.Enabled=vip.Checked;};
        role.SelectedIndexChanged += delegate {
            vip.Enabled=role.SelectedIndex!=4;
            if (!vip.Enabled) vip.Checked=false;
            details.Text=role.SelectedIndex==4 ? "Full administrator access and unlimited Auto Play." :
                         role.SelectedIndex==0 ? "One hour of Auto Play daily. VIP grants unlimited time." :
                         role.SelectedIndex==1 ? "Use /activategm in game to enable moderator commands." :
                         "GM permissions activate automatically at login.";
        };
        role.SelectedIndex=0;
        status=Caption("Use letters, digits or underscores for the account name.",24,350,394,66,Muted);
        create.Text="Create account";
        create.SetBounds(24,424,394,44);
        create.FlatStyle=FlatStyle.Flat;
        create.FlatAppearance.BorderSize=0;
        create.BackColor=Color.FromArgb(21,85,98);
        create.ForeColor=Color.White;
        create.Click+=CreateAccount;
        Controls.Add(create);
        AcceptButton=create;
    }

    internal static string Digest(string name, string secret)
    {
        // Match LoginProtocol::WritePassword, including password case.
        byte[] input = Encoding.ASCII.GetBytes(name.ToUpperInvariant()+":"+secret);
        try {
            using (var hash=SHA256.Create())
                return BitConverter.ToString(hash.ComputeHash(input)).Replace("-","");
        } finally { Array.Clear(input,0,input.Length); }
    }

    internal static void Insert(SqlConnection db, SqlTransaction tx, string name, string secret, int level, int duration)
    {
        if (!Regex.IsMatch(name,@"\A[A-Za-z0-9_]{1,31}\z"))
            throw new ArgumentException("Use 1 to 31 letters, digits or underscores for the account name.");
        if (!Regex.IsMatch(secret,@"\A[!-~]{1,31}\z"))
            throw new ArgumentException("Use 1 to 31 printable English keyboard characters without spaces for the password.");
        if (level<0 || level>4 || duration<0 || duration>3650) throw new ArgumentException("Invalid account settings.");
        using (var cmd=db.CreateCommand()) {
            cmd.Transaction=tx;
            cmd.CommandTimeout=10;
            cmd.CommandText=@"
IF EXISTS (SELECT 1 FROM dbo.UserInfo WITH (UPDLOCK,HOLDLOCK) WHERE AccountName=@name)
    THROW 51001,'Account already exists.',1;
INSERT dbo.UserInfo (AccountName,Password,RegisDay,Flag,Active,ActiveCode,Coins,Email,
    GameMasterType,GameMasterLevel,GameMasterMacAddress,CoinsTraded)
VALUES (@name,@digest,CONVERT(varchar(19),GETDATE(),120),@flags,1,'',0,'',@gm,@level,'',0);
DECLARE @id int=CONVERT(int,SCOPE_IDENTITY());
IF @days>0
    INSERT dbo.AutoPlayAccount(AccountID,VipUntil) VALUES (@id,DATEADD(day,@days,SYSDATETIME()));";
            cmd.Parameters.Add("@name",SqlDbType.VarChar,32).Value=name;
            cmd.Parameters.Add("@digest",SqlDbType.VarChar,64).Value=Digest(name,secret);
            cmd.Parameters.Add("@flags",SqlDbType.Int).Value=level==0?98:114;
            cmd.Parameters.Add("@gm",SqlDbType.Int).Value=level==0?0:1;
            cmd.Parameters.Add("@level",SqlDbType.Int).Value=level;
            cmd.Parameters.Add("@days",SqlDbType.Int).Value=duration;
            cmd.ExecuteNonQuery();
        }
    }

    void CreateAccount(object sender, EventArgs args)
    {
        status.ForeColor=Color.Firebrick;
        if (password.Text!=confirm.Text) {status.Text="Passwords do not match.";confirm.Focus();return;}
        string name=account.Text;
        int level=role.SelectedIndex;
        int duration=vip.Checked?(int)days.Value:0;
        string summary=role.Text+(duration>0?" with "+duration+" VIP days":"");
        if (level>0 && MessageBox.Show(this,"Create "+name+" as "+summary+"?","Confirm staff access",
            MessageBoxButtons.YesNo,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)!=DialogResult.Yes) return;
        create.Enabled=false;
        try {
            using (var db=new SqlConnection(Connection)) {
                db.Open();
                using (var tx=db.BeginTransaction()) {
                    Insert(db,tx,name,password.Text,level,duration);
                    tx.Commit();
                }
            }
            status.ForeColor=Color.DarkGreen;
            status.Text="Created "+name+" as "+summary+".";
            account.Clear();password.Clear();confirm.Clear();
            role.SelectedIndex=0;vip.Checked=false;days.Value=30;account.Focus();
        } catch (ArgumentException ex) {status.Text=ex.Message;}
        catch (SqlException ex) {
            status.Text=ex.Number==51001 || ex.Number==2627 || ex.Number==2601 ?
                "Account already exists. Choose a different name." :
                "SQL error "+ex.Number+". Check the local database service and Windows permissions.";
        } finally {create.Enabled=true;}
    }
}
