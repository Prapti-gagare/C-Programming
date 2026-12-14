#include <iostream>
#include <mpi.h>
#include <vector>
#include <fstream>
#include <cmath>

using namespace std;

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int rank, size;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    int dim = sqrt(size);

    if (dim * dim != size)
    {
        if (rank == 0)
            cout << "Number of processors must be a perfect square!" << endl;

        MPI_Finalize();
        return 0;
    }

    int n = 0;
    int valid = 1;

    vector<int> A, B, C;


    if (rank == 0)
    {
        ifstream fin("input.txt");

        if (!fin)
        {
            cout << "Cannot open input.txt!" << endl;
            valid = 0;
        }
        else
        {
            fin >> n;

            if (!fin || n <= 0)
            {
                cout << "Invalid matrix dimension!" << endl;
                valid = 0;
            }
            else
            {
                A.resize(n * n);
                B.resize(n * n);

                for (int i = 0; i < n * n; i++)
                {
                    if (!(fin >> A[i]))
                    {
                        valid = 0;
                        break;
                    }
                }

                for (int i = 0; i < n * n && valid; i++)
                {
                    if (!(fin >> B[i]))
                    {
                        valid = 0;
                        break;
                    }
                }

                if (!valid)
                    cout << "Invalid matrix input!" << endl;
            }

            fin.close();
        }
    }

    MPI_Bcast(&valid, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (!valid)
    {
        MPI_Finalize();
        return 0;
    }

    MPI_Bcast(&n, 1, MPI_INT, 0, MPI_COMM_WORLD);


    int N = ((n + dim - 1) / dim) * dim;

    int local_n = N / dim;


    vector<int> A_pad(N * N, 0);
    vector<int> B_pad(N * N, 0);
    vector<int> C(n * n, 0);


    if (rank == 0)
    {
        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                A_pad[i * N + j] = A[i * n + j];
                B_pad[i * N + j] = B[i * n + j];
            }
        }
    }


    vector<int> A_local(local_n * local_n);
    vector<int> B_local(local_n * local_n);
    vector<int> C_local(local_n * local_n, 0);


    int dimension_vector[2] = {dim, dim};
    int period[2] = {1, 1};
    int reorder = 0;

    MPI_Comm Prapti;

    MPI_Cart_create(
        MPI_COMM_WORLD,
        2,
        dimension_vector,
        period,
        reorder,
        &Prapti
    );

    int coords[2];
    int new_rank;

    MPI_Comm_rank(Prapti, &new_rank);

    MPI_Cart_coords(
        Prapti,
        new_rank,
        2,
        coords
    );


    vector<int> send_A(size * local_n * local_n);
    vector<int> send_B(size * local_n * local_n);

    if (rank == 0)
    {
        for (int r = 0; r < size; r++)
        {
            int process_coords[2];

            MPI_Cart_coords(
                Prapti,
                r,
                2,
                process_coords
            );

            int row = process_coords[0] * local_n;
            int col = process_coords[1] * local_n;

            for (int i = 0; i < local_n; i++)
            {
                for (int j = 0; j < local_n; j++)
                {
                    int index = r * local_n * local_n
                              + i * local_n + j;

                    send_A[index] =
                        A_pad[(row + i) * N + col + j];

                    send_B[index] =
                        B_pad[(row + i) * N + col + j];
                }
            }
        }
    }


    MPI_Scatter(
        send_A.data(),
        local_n * local_n,
        MPI_INT,
        A_local.data(),
        local_n * local_n,
        MPI_INT,
        0,
        Prapti
    );


    MPI_Scatter(
        send_B.data(),
        local_n * local_n,
        MPI_INT,
        B_local.data(),
        local_n * local_n,
        MPI_INT,
        0,
        Prapti
    );

    int left, right, up, down;

    MPI_Status status;

    vector<int> temp_A(local_n * local_n);
    vector<int> temp_B(local_n * local_n);


    MPI_Cart_shift(
        Prapti,
        1,
        -coords[0],
        &right,
        &left
    );

    MPI_Sendrecv(
        A_local.data(),
        local_n * local_n,
        MPI_INT,
        left,
        1,
        temp_A.data(),
        local_n * local_n,
        MPI_INT,
        right,
        1,
        Prapti,
        &status
    );

    A_local = temp_A;


    MPI_Cart_shift(
        Prapti,
        0,
        -coords[1],
        &down,
        &up
    );

    MPI_Sendrecv(
        B_local.data(),
        local_n * local_n,
        MPI_INT,
        up,
        2,
        temp_B.data(),
        local_n * local_n,
        MPI_INT,
        down,
        2,
        Prapti,
        &status
    );

    B_local = temp_B;


    for (int k = 0; k < dim; k++)
    {

        for (int i = 0; i < local_n; i++)
        {
            for (int j = 0; j < local_n; j++)
            {
                for (int x = 0; x < local_n; x++)
                {
                    C_local[i * local_n + j] +=
                        A_local[i * local_n + x] *
                        B_local[x * local_n + j];
                }
            }
        }


        if (k < dim - 1)
        {

            MPI_Cart_shift(
                Prapti,
                1,
                -1,
                &right,
                &left
            );


            MPI_Cart_shift(
                Prapti,
                0,
                -1,
                &down,
                &up
            );

            MPI_Sendrecv(
                A_local.data(),
                local_n * local_n,
                MPI_INT,
                left,
                3,
                temp_A.data(),
                local_n * local_n,
                MPI_INT,
                right,
                3,
                Prapti,
                &status
            );

            MPI_Sendrecv(
                B_local.data(),
                local_n * local_n,
                MPI_INT,
                up,
                4,
                temp_B.data(),
                local_n * local_n,
                MPI_INT,
                down,
                4,
                Prapti,
                &status
            );

            A_local = temp_A;
            B_local = temp_B;
        }
    }


    vector<int> result(size * local_n * local_n);

    MPI_Gather(
        C_local.data(),
        local_n * local_n,
        MPI_INT,
        result.data(),
        local_n * local_n,
        MPI_INT,
        0,
        Prapti
    );


    if (rank == 0)
    {
        vector<int> C_pad(N * N, 0);

        for (int r = 0; r < size; r++)
        {
            int process_coords[2];

            MPI_Cart_coords(
                Prapti,
                r,
                2,
                process_coords
            );

            int row = process_coords[0] * local_n;
            int col = process_coords[1] * local_n;

            for (int i = 0; i < local_n; i++)
            {
                for (int j = 0; j < local_n; j++)
                {
                    int index = r * local_n * local_n
                              + i * local_n + j;

                    C_pad[(row + i) * N + col + j] =
                        result[index];
                }
            }
        }


        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                C[i * n + j] = C_pad[i * N + j];
            }
        }


        cout << "\nMatrix A x B = C\n";
        cout << "Dimension: " << n << " x " << n << endl;

        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                cout << C[i * n + j] << "\t";
            }

            cout << endl;
        }


        ofstream fout("output.txt");

        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                fout << C[i * n + j] << "\t";
            }

            fout << endl;
        }

        fout.close();

        cout << "\nResult saved in output.txt" << endl;
    }

    MPI_Comm_free(&Prapti);

    MPI_Finalize();

    return 0;
}
